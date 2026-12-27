#!/usr/bin/env python3
"""Point the PvZ 1.0.0.1051 executable's single 'main.pak' filename literal at
main_el.pak.

The literal is at VA 0x6712A8. Its storage is exactly 12 bytes:
    'main.pak' + NUL + 3 padding NULs
which is also exactly the length of 'main_el.pak' + NUL. The following string
"Notify" at VA 0x6712B4 is not touched. File offset for VA 0x6712A8 is
0x2712A8 (image base 0x400000, .rdata VMA 0x652000 / file offset 0x252000).

Usage:
    python patch-exe-main-el.py <PlantsVsZombies.exe> [--backup <path>]
"""

from __future__ import annotations

import argparse
import hashlib
import shutil
import sys
from pathlib import Path

OFFSET = 0x2712A8
OLD = b"main.pak\x00\x00\x00\x00"
NEW = b"main_el.pak\x00"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("exe", type=Path)
    ap.add_argument("--backup", type=Path)
    args = ap.parse_args()

    data = bytearray(args.exe.read_bytes())
    current = bytes(data[OFFSET:OFFSET + 12])
    if current == NEW:
        print("already patched:", args.exe)
        return 0
    if current != OLD:
        print("unexpected bytes at 0x2712A8:", current.hex(" "), file=sys.stderr)
        return 1
    if args.backup:
        shutil.copy2(args.exe, args.backup)
        print("backup:", args.backup)
    data[OFFSET:OFFSET + 12] = NEW
    args.exe.write_bytes(data)
    print("patched:", args.exe)
    print("sha256:", hashlib.sha256(args.exe.read_bytes()).hexdigest())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
