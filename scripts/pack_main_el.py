#!/usr/bin/env python3
"""Build the LeafVZ main_el.pak from the unpacked original (原) resources.

PAK format follows the PopCap/PvZ main.pak layout implemented by PvZ Toolkit
(inc/pak.h, src/pak.cpp): every byte is XOR 0xF7; 8-byte header
(magic 0xBAC04AC0, version 0), then records
    uint8 0x00 | uint8 name_len | name (UTF-8) | uint32 size | uint64 FILETIME
followed by one 0x80 terminator byte and the concatenated file contents in
record order.  The engine's package loader is redirected to this filename by
the executable's main.pak literal (see patch-exe-main-el.py).

The directory traversal intentionally mirrors PvZ Toolkit's find_files():
recurse into a directory at the point where directory enumeration returns it,
preserving FindFirstFile order, and skip "."/".."/"thumbs.db".
"""

from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import struct
import sys
from pathlib import Path

MAGIC = 0xBAC04AC0
VERSION = 0
XOR = 0xF7
FILETIME_EPOCH_DELTA = 11644473600


def encrypt(data: bytes) -> bytes:
    return bytes(b ^ XOR for b in data)


def find_files(root: Path, prefix: str = "") -> list[tuple[str, int, int]]:
    """Return (relative Windows path, size, FILETIME) in the same order as
    PvZ Toolkit's recursive FindFirstFile traversal."""
    out: list[tuple[str, int, int]] = []
    with os.scandir(root) as it:
        for entry in it:
            name = entry.name
            if name in (".", "..") or name.lower() == "thumbs.db":
                continue
            if entry.is_dir(follow_symlinks=False):
                out.extend(find_files(Path(entry.path), prefix + name + "\\"))
            else:
                st = entry.stat(follow_symlinks=False)
                ft = int((st.st_mtime + FILETIME_EPOCH_DELTA) * 10_000_000)
                out.append((prefix + name, st.st_size, ft))
    return out


def build_stage(base_cache: Path, loose_root: Path, stage: Path) -> None:
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True)
    # Copy the unpacked 原 cache (2413 files: images/compiled/data/particles/
    # reanim/sounds + properties/LawnStrings.txt + properties/resources.xml).
    shutil.copytree(base_cache, stage, dirs_exist_ok=True)
    # Use the corrected 5077 manifest (base + BACKGROUND7/8 + R6E/M6E/FLE_BACKGROUND).
    shutil.copy2(loose_root / "properties" / "resources.xml",
                 stage / "properties" / "resources.xml")
    # Add the 5077 six-row backgrounds, the FLE Flood background, the PRE Pool-Reversed
    # background, the MG6E Mush Garden-6Rows background and the redrawn 1400x600 Aquarium,
    # Mushroom Garden and greenhouse backgrounds (overriding the 800x600 base).
    for name in ("background7.jpg", "background8.jpg", "R6E_background.png",
                 "M6E_background.jpg", "FLE_background.jpg", "PRE_background.png",
                 "MG6E_background.jpg",
                 "aquarium1.jpg", "Background_MushroomGarden.jpg", "Background_Greenhouse.jpg"):
        shutil.copy2(loose_root / "images" / name, stage / "images" / name)


def pack(stage: Path, out_pak: Path) -> list[tuple[str, int, int]]:
    files = find_files(stage)
    if not files:
        raise RuntimeError("empty stage")
    if len(files) >= 65536:
        raise RuntimeError("too many files")
    buf = bytearray()
    buf += struct.pack("<II", MAGIC, VERSION)
    for name, size, ft in files:
        name_b = name.encode("utf-8")
        if len(name_b) > 255:
            raise RuntimeError(f"name too long: {name}")
        buf += b"\x00" + bytes([len(name_b)]) + name_b
        buf += struct.pack("<I", size) + struct.pack("<Q", ft)
    buf += b"\x80"
    for name, size, ft in files:
        data = (stage / Path(name.replace("\\", "/"))).read_bytes()
        if len(data) != size:
            raise RuntimeError(f"size changed: {name}")
        buf += data
    encrypted = encrypt(bytes(buf))
    out_pak.write_bytes(encrypted)
    return files


def parse_pak(path: Path):
    raw = path.read_bytes()
    dec = encrypt(raw)  # XOR is its own inverse
    magic, ver = struct.unpack_from("<II", dec, 0)
    if magic != MAGIC or ver != VERSION:
        raise RuntimeError(f"bad header {magic:#x} {ver:#x}")
    off = 8
    entries: list[tuple[str, int, int, int]] = []
    while True:
        flag = dec[off]
        off += 1
        if flag != 0 or flag == 0x80:
            break
        nl = dec[off]
        off += 1
        name = dec[off:off + nl].decode("utf-8")
        off += nl
        size = struct.unpack_from("<I", dec, off)[0]
        off += 4
        ft = struct.unpack_from("<Q", dec, off)[0]
        off += 8
        entries.append((name, size, ft, off))
    content_start = off
    if content_start + sum(e[1] for e in entries) != len(dec):
        raise RuntimeError("catalog/data size mismatch")
    return raw, dec, entries, content_start


def verify(stage: Path, out_pak: Path) -> None:
    files = find_files(stage)
    raw, dec, entries, content_start = parse_pak(out_pak)
    if len(entries) != len(files):
        raise RuntimeError(f"entry count {len(entries)} != {len(files)}")
    offset = content_start
    for (name, size, ft, _), (sname, ssize, sft) in zip(entries, files):
        if name != sname or size != ssize:
            raise RuntimeError(f"entry mismatch {name} {size} vs {sname} {ssize}")
        data = dec[offset:offset + size]
        source = (stage / Path(name.replace("\\", "/"))).read_bytes()
        if data != source:
            raise RuntimeError(f"content mismatch {name}")
        offset += size
    if offset != len(dec):
        raise RuntimeError("trailing data")
    print(f"stage files: {len(files)}")
    print(f"pak size: {len(raw)}")
    print(f"pak sha256: {hashlib.sha256(raw).hexdigest()}")
    print("first 3:", [e[0] for e in entries[:3]])
    print("last 3:", [e[0] for e in entries[-3:]])
    print("backgrounds:", [e[0] for e in entries if "background7" in e[0].lower() or "background8" in e[0].lower() or "r6e_background" in e[0].lower() or "m6e_background" in e[0].lower() or "fle_background" in e[0].lower() or "pre_background" in e[0].lower() or "mg6e_background" in e[0].lower()])
    print("properties:", [(e[0], e[1]) for e in entries if e[0].lower().startswith("properties")])


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--base-cache", required=True, type=Path)
    ap.add_argument("--loose-root", required=True, type=Path)
    ap.add_argument("--stage", required=True, type=Path)
    ap.add_argument("--out", required=True, type=Path)
    args = ap.parse_args()
    build_stage(args.base_cache, args.loose_root, args.stage)
    pack(args.stage, args.out)
    verify(args.stage, args.out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
