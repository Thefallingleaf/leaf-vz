"""Create a fresh, local, save-isolated LeafVZ achievement test directory."""
import argparse
from pathlib import Path
import re
import shutil
import struct
import subprocess

from package_windows import MOD, ROOT, RUNTIME, check, digest
from pack_achievements import verified


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path, help="merged LeafVZ main_el.pak")
    parser.add_argument("--runtime", type=Path, default=ROOT / "Plants_Vs_Zombies_V1.0.0.1051_EN")
    parser.add_argument("--name", default="preview", help="new test directory suffix")
    args = parser.parse_args()
    if not re.fullmatch(r"[a-zA-Z0-9_-]{1,32}", args.name):
        parser.error("Use a simple directory suffix")
    dest = stage(args.package, args.runtime, args.name)
    print(dest / "PlantsVsZombies.exe")


def stage(package, runtime, name, *, suite=False):
    if not re.fullmatch(r"[a-zA-Z0-9_-]{1,32}", name):
        raise ValueError("Use a simple directory suffix")
    package = package.resolve(strict=True)
    assets = verified(package.read_bytes())
    runtime = runtime.resolve(strict=True)
    dest = ROOT / "build" / ("LeafVZ-live2-ach-" + name)
    dest.mkdir(parents=True, exist_ok=False)
    # Never copy an existing bass.dll, settings, caches or player files.
    for key in [*RUNTIME, *MOD]:
        if key in ("bass.dll", "main_el.pak"):
            continue
        src = (runtime / key).resolve(strict=True)
        check(runtime in src.parents, f"Path leaves runtime directory: {key}")
        data = src.read_bytes()
        if key in RUNTIME:
            check(digest(data) == RUNTIME[key], f"Unexpected runtime file: {key}")
        out = dest / key
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(data)
    (dest / "userdata").mkdir()
    (dest / "userdata/users.dat").write_bytes(struct.pack("<IH", 14, 0))
    (dest / "main_el.pak").write_bytes(assets)
    shell = shutil.which("pwsh.exe") or "powershell.exe"
    subprocess.run([shell, "-NoProfile", "-ExecutionPolicy", "Bypass",
                    "-File", str(ROOT / "scripts/build.ps1"), "-OutDir", str(dest),
                    "-AchievementSuite" if suite else "-AchievementQA"], check=True, cwd=ROOT)
    return dest


if __name__ == "__main__":
    main()
