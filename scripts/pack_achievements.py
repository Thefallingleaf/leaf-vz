"""Add the achievement files to LeafVZ main_el.pak without changing any base entry."""
import argparse
from hashlib import sha256
from pathlib import Path
import re
import struct

from pack_main_el import MAGIC, VERSION, XOR

BASE = "70786A0BB6192D76DD59227A6378AB68F1DA616B990A95EC97C648343297F6D0"
SOURCE = "469A5657AF279DB0AC7DDFAE96CDC47A33E030B339B244F22631D72B2B1F0002"
EXPECTED = "CDE1242648496F1DB3D2F736C34BA655C18FA4975072054C8522728CD914809F"
PREFIX = "achievements\\"
MASK = bytes(x ^ XOR for x in range(256))


def resource_names():
    # Share the runtime allowlist and slot order. Do not match filenames by prefix.
    header = Path(__file__).resolve().parents[1] / "mod_source" / "achievement_assets.h"
    section = header.read_text(encoding="utf8").split("files[FileCount]={", 1)[1].split("};", 1)[0]
    names = [s.replace("\\\\", "\\") for s in re.findall(r'"([^"]+)"', section)]
    if len(names) != 27 or len(set(names)) != 27:
        raise ValueError("Review the achievement resource table")
    return names


def unpack(raw, expected):
    if sha256(raw).hexdigest().upper() != expected:
        raise ValueError(f"Expected PAK SHA256 {expected}")
    data = raw.translate(MASK)
    if struct.unpack_from("<II", data) != (MAGIC, VERSION):
        raise ValueError("Unexpected PAK header")
    pos, size = 8, 0
    offsets = {}
    while data[pos] == 0:
        length = data[pos + 1]
        key = data[pos + 2:pos + 2 + length].decode("utf8").lower().replace("/", "\\")
        count = struct.unpack_from("<I", data, pos + 2 + length)[0]
        if key in offsets:
            raise ValueError(f"Duplicate {key}")
        offsets[key] = (size, count)
        size += count
        pos += length + 14
    if data[pos] != 128 or pos + 1 + size != len(data):
        raise ValueError("Incomplete PAK catalog")
    body = memoryview(data)[pos + 1:]
    return data[:pos], body, {k: body[o:o+n] for k, (o, n) in offsets.items()}


def merge(base, source):
    catalog, body, old = unpack(base, BASE)
    _, _, assets = unpack(source, SOURCE)
    if any(k.startswith(PREFIX) for k in old):
        raise ValueError("Base already contains the achievement directory")
    index = bytearray(catalog)
    content = bytearray()
    for key in resource_names():
        payload = assets[key]
        if key == "properties\\default.xml":
            xml = bytes(payload)
            first = xml.index(b'<String id="Home Lawn Security"')
            last = xml.index(b'</String>', xml.index(b'<String id="ACHIEVEMENTS"', first))
            strings = xml[first:last + len(b'</String>')]
            if strings.count(b'<String id="') != 43:
                raise ValueError("Expected 20 pairs and three UI strings")
            payload = b'<Properties>\n' + strings + b'\n</Properties>\n'
        name = (PREFIX + key).encode("ascii")
        index += bytes([0, len(name)]) + name + struct.pack("<IQ", len(payload), 0)
        content += payload
    return b''.join((index, b"\x80", body, content)).translate(MASK)


def verified(data):
    if sha256(data).hexdigest().upper() != EXPECTED:
        raise ValueError("Expected the merged LeafVZ main_el.pak with achievement resources")
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=Path, help="verified 3.1.2-alpha main_el.pak")
    parser.add_argument("source", type=Path, help="local 1073 Chinese project resource input")
    parser.add_argument("--out", type=Path, default=Path(__file__).resolve().parents[1] / "build" / "ach-resources")
    args = parser.parse_args()
    base = args.base.read_bytes()
    data = verified(merge(base, args.source.read_bytes()))
    original, body, old = unpack(base, BASE)
    index, merged, entries = unpack(data, EXPECTED)
    additions = {PREFIX + name for name in resource_names()}
    if not (index.startswith(original) and merged[:len(body)] == body and entries.keys() == old.keys() | additions):
        raise ValueError("Base content changed or incomplete achievement tree")
    args.out.mkdir(parents=True, exist_ok=True)
    dest = args.out / "main_el.pak"
    if not dest.exists():
        with dest.open("xb") as out:
            out.write(data)
    verified(dest.read_bytes())
    print(f"{dest} | {len(old)} + {len(additions)} entries | {len(data)} bytes | {EXPECTED}")


if __name__ == "__main__":
    main()
