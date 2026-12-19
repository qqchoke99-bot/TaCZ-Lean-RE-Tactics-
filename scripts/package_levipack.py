#!/usr/bin/env python3
"""Package the ARM64 Levi native library as an importable .levipack."""

import argparse
import json
import zipfile
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--library", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()

    if not args.library.is_file():
        parser.error(f"native library not found: {args.library}")

    manifest = {
        "type": "preload-native",
        "name": "TaCZ: Lean (RE-Tactics)",
        "author": "qqchoke99-bot",
        "description": "Hold lean with adjustable local-camera roll and lateral offset for Levi",
        "version": "0.1.2",
        "entry": "libTaczLeanRE.so",
        "minecraft_versions": ["1.26.62.1"],
    }

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as pack:
        pack.writestr("manifest.json", json.dumps(manifest, indent=2) + "\n")
        pack.write(args.library, "libTaczLeanRE.so")
    print(f"Created {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
