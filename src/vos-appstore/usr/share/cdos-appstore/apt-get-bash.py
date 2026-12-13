#!/usr/bin/python3 -I
"""Handle NFS stdin commands and report results over its loopback UDP protocol."""
import os
import re
import socket
import subprocess
import sys
from pathlib import Path


def ensure_catalogue(packages):
    lists = Path("/var/lib/apt/lists")
    if any(lists.glob("linux.hocdev.com_nfscdos_dists_3.0_softwarecenter_binary-amd64_Packages*")):
        candidates = subprocess.run(["/usr/bin/apt-cache", "policy", *packages],
                                    capture_output=True, text=True, env=dict(os.environ, LC_ALL="C"))
        if len(re.findall(r"^  Candidate: (?!\(none\))\S+", candidates.stdout, re.M)) == len(packages):
            return True
    return subprocess.run(
        ["/usr/bin/apt-get", "-o", "Acquire::Retries=2", "update"],
        stdin=subprocess.DEVNULL,
    ).returncode == 0 or any(lists.glob("*_binary-amd64_Packages*"))

def installed(package):
    state = subprocess.run(["/usr/bin/dpkg-query", "-W", "-f=${db:Status-Status}", package],
                           capture_output=True, text=True)
    return state.stdout == "installed"


port = int(sys.argv[1]) if len(sys.argv) > 1 else 8688
if not 1024 <= port <= 65535:
    sys.exit(2)
with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as channel:
    for line in sys.stdin:
        fields = line.split()
        if not fields or fields[0] == "exit":
            break
        action, *packages = fields
        if action not in ("install", "remove", "upgrade") or not packages:
            continue
        result = "failed"
        valid = all(re.fullmatch(r"[a-z0-9][a-z0-9+.-]+(:amd64)?", p) for p in packages)
        if valid and (action == "remove" or ensure_catalogue(packages)):
            command = ["remove"] if action == "remove" else ["install", "--no-remove"]
            if action == "upgrade":
                command.append("--only-upgrade")
            proc = subprocess.run(["/usr/bin/apt-get", "-o", "Acquire::Retries=2", "-y",
                                   *command, "--", *packages], stdin=subprocess.DEVNULL,
                                  env=dict(os.environ, DEBIAN_FRONTEND="noninteractive"))
            if proc.returncode == 0 and all(installed(p) == (action != "remove") for p in packages):
                result = "success"
        message = f"{action};{packages[0]};{result};;;;;no;no;"
        channel.sendto(message.encode(), ("127.0.0.1", port))
