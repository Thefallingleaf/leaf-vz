"""Prepare a new local QA copy from the user's 2.2.2-alpha and CN V2 files.

Uses a fresh subdirectory of build/. Does not run the game or copy userdata.
The game itself shares Windows ProgramData with other installations.
"""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path, PureWindowsPath
import csv
import shutil
import struct
import subprocess
import sys

from pack_main_el import encrypt, parse_pak

ROOT = Path(__file__).resolve().parents[1]
EXPECTED = {
    'PlantsVsZombies.exe': 'C8F7D869B3CA944A430899A57E3E8A1CE14DE93AB06232269CC06E07E9CB3193',
    'bass_original.dll': '3627ADEF7E04DD7AA9B8E116D0AFC11DCEE40D0E09D573210A4F86BDC81A80B6',
    'main_el.pak': '95E211BD69996AD265039E6176B4CAD49177363C8720FCFAC26CB2177F1CD899',
}


def bilingual_pack(stable, cn, mapping, dest):
    """Append the 87 localized resources, preserving all original payloads."""
    _, plain, entries, start = parse_pak(stable)
    names = set()
    header = bytearray(plain[:start-1])
    data = bytearray(plain[start:])
    with mapping.open(encoding="utf-8-sig", newline="") as inp:
        for row in csv.DictReader(inp, delimiter='\t'):
            rel = PureWindowsPath(row['loose_path'])
            if rel.anchor or '..' in rel.parts or rel.parts[0] not in {
                    'data', 'images', 'particles', 'properties', 'reanim'}:
                raise ValueError(f'Invalid mapped path: {rel}')
            name = ('zh\\' + str(rel)).encode('utf-8')
            src = cn.joinpath(*rel.parts).resolve(strict=True)
            if name.lower() in names or cn not in src.parents:
                raise ValueError(f'Invalid or duplicate resource: {rel}')
            names.add(name.lower())
            content = src.read_bytes()
            if len(content) != int(row['loose_size']):
                raise ValueError(f'Unexpected resource size: {rel}')
            ft = src.stat().st_mtime_ns // 100 + 116444736000000000
            header += bytes([0, len(name)]) + name + struct.pack('<IQ', len(content), ft)
            data += content
    if len(names) != 87 or b'zh\\properties\\lawnstrings.txt' not in names:
        raise ValueError('Incomplete CN V2 resource list')
    with dest.open('xb') as f:
        f.write(encrypt(header + b'\x80' + data))
    _, check, catalog, pos = parse_pak(dest)
    if len(catalog) != len(entries) + 87 or check[pos:] != data:
        raise ValueError('Failed to verify the test package')


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('english', type=Path, help='installed LeafVZ 2.2.2-alpha')
    parser.add_argument('cn', type=Path, help='original CN V2 directory')
    parser.add_argument('mapping', type=Path, help='CN-V2-pack-path-map.tsv')
    parser.add_argument('--name', default='LeafVZ-font6')
    args = parser.parse_args()
    en = args.english.resolve(strict=True)
    cn = args.cn.resolve(strict=True)
    dll = ROOT / 'mod_source/build/bass.dll'
    if b'3.1.2-alpha' not in dll.read_bytes():
        parser.error('Build the LeafVZ 3.1.2-alpha DLL first')
    build = (ROOT / 'build').resolve()
    out = (build / args.name).resolve()
    if out.parent != build or any(p in out.parents for p in (en, cn)):
        parser.error('Choose a single new folder under build/')
    for name, digest in EXPECTED.items():
        if sha256((en / name).read_bytes()).hexdigest().upper() != digest:
            parser.error(f'Unexpected 2.2.2-alpha input: {name}')
    out.mkdir(parents=True, exist_ok=False)
    subprocess.run([sys.executable, str(ROOT / 'scripts/gen_lang_fontx_glyphs.py'),
                    str(cn / 'font'), str(out / 'font')], check=True)
    bilingual_pack(en / 'main_el.pak', cn, args.mapping, out / 'main_el.pak')
    for name in ('properties', 'cursor'):
        if (en / name).is_dir():
            shutil.copytree(en / name, out / name, symlinks=True)
    shutil.copyfile(en / 'bass_original.dll', out / 'bass_original.dll')
    shutil.copyfile(dll, out / 'bass.dll')
    shutil.copyfile(en / 'PlantsVsZombies.exe', out / 'PlantsVsZombies.exe')
    print('Prepared', out)


if __name__ == '__main__':
    main()
