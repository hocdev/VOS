#!/usr/bin/env python3
"""Replace the first-run animation script in the pinned VOS resource pack."""

import gzip
from pathlib import Path
import sys

from replay_nfs_payload import VOS_RESOURCES, check_hash, read_pack, write_pack


def main():
    pack = Path(sys.argv[1])
    header, aliases, resources = read_pack(
        check_hash(pack.read_bytes(), VOS_RESOURCES, str(pack))
    )
    script = Path(__file__).with_name("welcome.js").read_bytes()
    resources[18218] = gzip.compress(script, mtime=0)
    replacement = pack.with_suffix(".pak.tmp")
    replacement.write_bytes(write_pack(header, aliases, resources))
    replacement.replace(pack)


if __name__ == "__main__":
    main()
