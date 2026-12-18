#!/usr/bin/env python3
"""Check the exact SDK target library and RVAs before building/testing hooks."""

import argparse
import hashlib
import struct
from pathlib import Path

EXPECTED_SHA256 = "4de40e1dcbbca6d4773af57fa6753afd991b95878bc5d51dcceaebf0d65283d8"

# These entry bytes are copied from the user-provided Addon-Limitless 0.2.3
# SDK guard set. RVAs are relative to libminecraftpe.so's load base.
GUARDS = {
    0x0B7CF9E8: bytes.fromhex(
        "ff0304d1ee3b00fded33086deb2b096de9230a6dfd7b0ba9fa670ca9f85f0da9"),
    0x11A19CC8: bytes.fromhex(
        "0a2442a9e80300aa0b0440f929010a8b290500d12afd43d3291540924ae57d92"),
    0x11A1C67C: bytes.fromhex(
        "ff4305d1fd7b11a9fc9300f9f65713a9f44f14a9fd43049155d03bd5f30300aa"),
    0x09B7F6D0: bytes.fromhex(
        "ff4301d1fd7b03a9f32300f9fdc3009153d03bd5e80300aae0230091691640f9"),
    0x09B8DBE0: bytes.fromhex(
        "ffc301d1fd7b04a9f52b00f9f44f06a9fd03019155d03bd5a81640f9a8831ff8"),
}


def read_rva(path: Path, rva: int, size: int) -> bytes:
    with path.open("rb") as library:
        header = library.read(64)
        if header[:4] != b"\x7fELF" or header[4] != 2 or header[5] != 1:
            raise ValueError("expected a 64-bit little-endian ELF shared library")
        phoff = struct.unpack_from("<Q", header, 32)[0]
        phentsize = struct.unpack_from("<H", header, 54)[0]
        phnum = struct.unpack_from("<H", header, 56)[0]
        for index in range(phnum):
            library.seek(phoff + index * phentsize)
            ph = library.read(phentsize)
            p_type, = struct.unpack_from("<I", ph, 0)
            if p_type != 1:  # PT_LOAD
                continue
            p_offset = struct.unpack_from("<Q", ph, 8)[0]
            p_vaddr = struct.unpack_from("<Q", ph, 16)[0]
            p_filesz = struct.unpack_from("<Q", ph, 32)[0]
            if p_vaddr <= rva and rva + size <= p_vaddr + p_filesz:
                library.seek(p_offset + rva - p_vaddr)
                return library.read(size)
    raise ValueError(f"RVA 0x{rva:x} is not in a file-backed PT_LOAD segment")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("libminecraftpe", type=Path)
    args = parser.parse_args()
    path = args.libminecraftpe

    hasher = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            hasher.update(chunk)
    digest = hasher.hexdigest()
    if digest != EXPECTED_SHA256:
        raise SystemExit(f"SHA-256 mismatch: {digest}")
    for rva, expected in GUARDS.items():
        actual = read_rva(path, rva, len(expected))
        if actual != expected:
            raise SystemExit(f"fingerprint mismatch at RVA 0x{rva:x}: {actual.hex()}")

    print(f"Target OK: {path} ({digest})")
    print(f"Matched {len(GUARDS)} guarded RVAs for Minecraft 1.26.62.1")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
