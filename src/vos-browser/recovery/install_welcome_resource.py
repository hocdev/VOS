#!/usr/bin/env python3
"""Update the first-run page in the pinned VOS resource pack."""

import gzip
import json
from pathlib import Path
import sys

from replay_nfs_payload import VOS_RESOURCES, check_hash, read_pack, write_pack


WELCOME_STYLE = 18215
WELCOME_SCRIPT = 18218
WELCOME_SLIDES = (18252, 18220, 18225, 18230, 18235, 18250, 18258)
WELCOME_FONT = "sans-serif"


def main():
    pack = Path(sys.argv[1])
    header, aliases, resources = read_pack(
        check_hash(pack.read_bytes(), VOS_RESOURCES, str(pack))
    )
    script = Path(__file__).with_name("welcome.js").read_bytes()
    resources[WELCOME_SCRIPT] = gzip.compress(script, mtime=0)
    style = gzip.decompress(resources[WELCOME_STYLE])
    style += f"\nbody, #btn_go {{ font-family: {WELCOME_FONT}; }}\n".encode()
    resources[WELCOME_STYLE] = gzip.compress(style, mtime=0)
    for resource_id in WELCOME_SLIDES:
        original = resources[resource_id]
        compressed = original.startswith(b"\x1f\x8b")
        animation = json.loads(gzip.decompress(original) if compressed else original)
        for font in animation["fonts"]["list"]:
            font["fFamily"] = WELCOME_FONT
        updated = json.dumps(animation, ensure_ascii=False, separators=(",", ":")).encode()
        resources[resource_id] = gzip.compress(updated, mtime=0) if compressed else updated
    replacement = pack.with_suffix(".pak.tmp")
    replacement.write_bytes(write_pack(header, aliases, resources))
    replacement.replace(pack)


if __name__ == "__main__":
    main()
