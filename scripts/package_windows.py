"""Build the Windows player ZIP from a verified LeafVZ mod and a local 1051 EN runtime."""
import argparse
from hashlib import sha256
from pathlib import Path
import re
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from pack_achievements import verified as verify_main_el

ROOT = Path(__file__).resolve().parents[1]
# Only these shared 1051 EN files may come from a local game folder.
RUNTIME = {
    "PlantsVsZombies.exe": "C8F7D869B3CA944A430899A57E3E8A1CE14DE93AB06232269CC06E07E9CB3193",
    "bass_original.dll": "3627ADEF7E04DD7AA9B8E116D0AFC11DCEE40D0E09D573210A4F86BDC81A80B6",
    "cursor/预设1/0.ani": "A3C14EAF15590009F37A54BFBC5052ADFB28AA138EE244E8D5403640DC9980C5",
    "cursor/预设1/1.ani": "96DD5DC69E99B660869BFE53C1C624C9F4AC3D5D70E5D986BF263DE725F52D42",
    "cursor/预设2/hand.ani": "FB98F0B4CBBCA308779451861280DE87BA772C2CC7DDA7EFB383D59B8B5CDC70",
    "cursor/预设2/pointer.cur": "AC101BF871F4D3B57BF66E900562C5F28B1E1FC8C93EC200F001168D29C627F3",
    "properties/partner.xml": "AFA83947CFFE8CEFA9FEC0850148BF15A7C4EE3FCFB6972BDF29BD65085099D4",
    "properties/partner.xml.sig": "E59E7B89A543D3B32B85C2DA43744217CE20A37081342860E2CF5BEDE2C5260B",
    "properties/partner_logo.jpg": "8BEA233C40DDF74DECF3DDD0A3D4CEF8E1229CA3A756384E78D319ACA0B63113",
}
MOD = ["bass.dll", "main_el.pak"] + [
    f"font/font{i}.{ext}" for i in range(1, 7) for ext in ("bin", "dds")
]


def check(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return sha256(data).hexdigest().upper()


def windows_text(text):
    return text.replace("\n", "\r\n").encode("utf-8-sig")


def collect(version, refs, runtime):
    prefix = f"LeafVZ-{version}"
    payload = {}
    for name, expected in RUNTIME.items():
        path = (runtime / name).resolve(strict=True)
        check(runtime in path.parents, f"Path leaves runtime directory: {name}")
        payload[name] = path.read_bytes()
        check(digest(payload[name]) == expected, f"Unexpected 1051 EN runtime file: {name}")

    # Read only the named mod files. Verify the ZIP and standalone frozen copies agree.
    mod = refs / f"{prefix}.zip"
    with ZipFile(mod) as archive:
        check(sorted(archive.namelist()) == sorted(MOD), "Review changes to the mod file list")
        for name in MOD:
            payload[name] = archive.read(name)
            check(payload[name] == (refs / name).read_bytes(), f"Release mismatch: {name}")
    dll = payload["bass.dll"]
    integrated = b"ach: main_el.pak resources=" in dll
    if integrated or tuple(map(int, version.split("-")[0].split("."))) >= (3, 2):
        check(integrated, "DLL lacks integrated achievement support")
        verify_main_el(payload["main_el.pak"])
    check((f"LeafVZ {version}\0").encode("ascii") in dll, "Unexpected DLL version")
    check(b"qa: lang=" not in dll and "LeafVZ-QA-Live2".encode("utf-16-le") not in dll,
          "QA DLL is not a release build")

    docs = ROOT / ".docs"
    guide = (docs / "QUICK_START.txt").read_text(encoding="utf-8-sig")
    check(guide.startswith(f"LeafVZ {version} ") and prefix in guide and
          "PlantsVsZombies.exe" in guide, "Update QUICK_START.txt for this version")
    readme = (docs / "README-Windows.txt").read_text(encoding="utf-8-sig")
    payload["README.txt"] = windows_text(readme.replace("{version}", version))
    payload["QUICK_START.txt"] = windows_text(guide)
    return {f"{prefix}/{key}": content for key, content in payload.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version", help="release name, e.g. 3.2.0-alpha")
    parser.add_argument("--refs", required=True, type=Path, help="verified mod ZIP and matching mod files")
    parser.add_argument("--runtime", required=True, type=Path, help="local LeafVZ 1051 EN folder")
    parser.add_argument("--out", type=Path, default=ROOT / "build" / "release")
    args = parser.parse_args()
    if not re.fullmatch(r"\d+(?:\.\d+)+(?:-[A-Za-z0-9.-]+)?", args.version):
        parser.error("Expected a numeric version with an optional release stage")
    filename = f"LeafVZ-{args.version}-Windows.zip"
    target = args.out / filename
    sidecar = target.with_suffix(".zip.sha256")
    if target.exists() or sidecar.exists():
        parser.error("Output exists. Use --out with a fresh staging directory.")
    files = collect(args.version, args.refs, args.runtime.resolve(strict=True))
    args.out.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.out) as temp:
        path = Path(temp) / filename
        with ZipFile(path, "x") as archive:
            for name in sorted(files):
                # Stable entry timestamps, no host paths or local file permissions.
                info = ZipInfo(name)
                info.create_system = 0
                info.external_attr = 0x20
                archive.writestr(info, files[name], compress_type=ZIP_DEFLATED, compresslevel=7)
        with ZipFile(path) as archive:
            check(archive.namelist() == sorted(files), "Unexpected ZIP contents")
            extracted = Path(temp) / "test"
            archive.extractall(extracted)
            for name, content in files.items():
                check((extracted / name).read_bytes() == content, f"Extraction mismatch: {name}")
        data = path.read_bytes()
        checksum = digest(data)
        with target.open("xb") as stream:
            stream.write(data)
        check(digest(target.read_bytes()) == checksum, "Final ZIP checksum mismatch")
        with sidecar.open("x", encoding="ascii", newline="\n") as stream:
            stream.write(f"{checksum}  {filename}\n")
        print(f"{target} | {len(files)} files | SHA256 {checksum}")


if __name__ == "__main__":
    main()
