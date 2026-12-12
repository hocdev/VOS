#!/usr/bin/env python3
"""Recreate the VOS payload files from the extracted NFS browser in the ISO."""

import argparse
import hashlib
import io
from pathlib import Path
import shutil
import struct
import tarfile
import tempfile


NFS_EXECUTABLE = "6b361fd759c010dba68bb6933a7337bd7eceb35c6b0b9025ae0b65aa15408da7"
NFS_RESOURCES = "d41189036ff1704837f62bbe311b7130dc049d4610ab744d6545949617e6cea6"
VOS_EXECUTABLE = "60a03628f2c99bb5756d6b323fd20efbfc2a8e5831dcdfd50c736aebb8731a3b"
VOS_RESOURCES = "0fea0e2d91c40c94e58b5fabc0a0dcfdd0f5449e44f30379761ba639458c00b5"
VOS_VIETNAMESE = "1c6cc4c9281ed747be7f006891071c46315e8c9a8fe15a6d5f8af8a0ac65bdcd"
RESOURCE_IDS = (12789, 18218)


def check_hash(data, expected, name):
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f"Unexpected SHA-256 for {name}")
    return data


def read_pack(data):
    version, _, count, aliases = struct.unpack_from("<IB3xHH", data)
    if version != 5:
        raise ValueError(f"Expected GRIT data pack version 5, found {version}")
    entries = [
        struct.unpack_from("<HI", data, 12 + index * 6)
        for index in range(count + 1)
    ]
    first_offset = 12 + (count + 1) * 6 + aliases * 4
    if entries[0][1] != first_offset or entries[-1] != (0, len(data)):
        raise ValueError("Invalid GRIT data pack offsets")
    alias_table = data[12 + (count + 1) * 6:first_offset]
    resources = {}
    for (resource_id, start), (_, end) in zip(entries, entries[1:]):
        if not first_offset <= start <= end <= len(data):
            raise ValueError(f"Invalid offset for resource {resource_id}")
        resources[resource_id] = data[start:end]
    return data[:12], alias_table, resources


def patch_resources(data, reference):
    header, alias_table, resources = read_pack(data)
    _, _, reference_resources = read_pack(reference)
    for resource_id in RESOURCE_IDS:
        if resource_id not in resources:
            raise ValueError(f"Missing NFS resource {resource_id}")
        resources[resource_id] = reference_resources[resource_id]

    return write_pack(header, alias_table, resources)


def write_pack(header, alias_table, resources):
    offsets = bytearray()
    position = 12 + (len(resources) + 1) * 6 + len(alias_table)
    for resource_id, resource in resources.items():
        offsets.extend(struct.pack("<HI", resource_id, position))
        position += len(resource)
    offsets.extend(struct.pack("<HI", 0, position))
    return header + offsets + alias_table + b"".join(resources.values())


def read_vos_reference():
    payload = Path(__file__).resolve().parents[1] / "payload"
    original = b"".join(
        chunk.read_bytes()
        for chunk in sorted(payload.glob("vos-browser-opt.tar.xz.part*"))
    )
    expected = (payload / "SHA256SUMS").read_text(encoding="ascii").split()[0]
    check_hash(original, expected, "the reference VOS archive")
    with tarfile.open(fileobj=io.BytesIO(original), mode="r:xz") as archive:
        resources = archive.extractfile("resources.pak").read()
        vietnamese = archive.extractfile("locales/vi.pak").read()
    return (
        check_hash(resources, VOS_RESOURCES, "VOS resources.pak"),
        check_hash(vietnamese, VOS_VIETNAMESE, "VOS locales/vi.pak"),
    )


def replay(source, output):
    source = source.resolve(strict=True)
    output = output.resolve()
    if output.is_relative_to(source) or output.exists():
        raise ValueError("Output must be a new directory outside the source")
    if any((source / name).is_symlink()
           for name in ("nfs-browser", "resources.pak", "locales", "locales/vi.pak")):
        raise ValueError("Expected regular files and a real locales directory")

    executable = check_hash(
        (source / "nfs-browser").read_bytes(), NFS_EXECUTABLE, "the NFS executable"
    )
    executable = executable.replace(b"nfsbrowser", b"vosbrowser").replace(
        "nfsbrowser".encode("utf-16le"), "vosbrowser".encode("utf-16le")
    )
    check_hash(executable, VOS_EXECUTABLE, "the patched executable")

    nfs_resources = check_hash(
        (source / "resources.pak").read_bytes(), NFS_RESOURCES, "NFS resources.pak"
    )
    reference, vietnamese = read_vos_reference()
    resources = patch_resources(nfs_resources, reference)
    check_hash(resources, VOS_RESOURCES, "the patched resources.pak")

    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".vos-replay-", dir=output.parent) as tmp:
        stage = Path(tmp) / output.name
        shutil.copytree(source, stage, symlinks=True)
        for old, new in (
            ("nfs-browser", "vos-browser"),
            ("nfs-browser-sandbox", "vos-browser-sandbox"),
            ("nfsbrowser_100_percent.pak", "vosbrowser_100_percent.pak"),
            ("nfsbrowser_200_percent.pak", "vosbrowser_200_percent.pak"),
        ):
            (stage / old).rename(stage / new)
        (stage / "vos-browser").write_bytes(executable)
        (stage / "resources.pak").write_bytes(resources)
        (stage / "locales/vi.pak").write_bytes(vietnamese)
        stage.rename(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="extracted opt/nfs-browser directory")
    parser.add_argument("output", type=Path, help="new output directory")
    args = parser.parse_args()
    try:
        replay(args.source, args.output)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
