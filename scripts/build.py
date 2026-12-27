"""编译 LeafVZ DLL，或用仓库原有的 PAK 工具构建资源。"""

import argparse
import json
import os
from pathlib import Path, PureWindowsPath
import re
import runpy
import shutil
import struct
import subprocess
import tempfile

from _common import (ARTIFACTS, DLL, EXE, MANIFEST, OUT, PAK, ROOT,
                     add_game_dir, check_binary, check_file, check_game, cli, sha256)

SOURCE = ROOT / "mod_source"
PACKER = SOURCE / "main_el-pak-20261219" / "pack_main_el.py"


def compile_dll(src: Path, stage: Path, compiler: str | None) -> None:
    if src == SOURCE and (src / "yankai.h").exists():
        compiler = compiler or os.environ.get("CXX") or "g++"
        path = shutil.which(compiler)
        if not path:
            raise ValueError("请通过 --cxx 指定 i686 MinGW-w64 的 g++.exe")
        script = ROOT / "scripts" / "build.ps1"
        env = os.environ.copy()
        # Windows PowerShell needs its own module paths when launched from PowerShell 7.
        env.pop("PSMODULEPATH", None)
        subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass",
                        "-File", str(script), "-ToolchainBin", str(Path(path).resolve().parent),
                        "-OutDir", str(stage)], check=True, env=env)
        check_binary(stage / DLL)
        return
    # 发行快照共用上层的 embedded。优先使用快照自己的文件。
    shared = SOURCE if src.is_relative_to(SOURCE) else src
    for name in ("pvzopt.cpp", "hookstub.S", "bass.def"):
        check_file(src / name)
    missing = set()
    for name in ("pvzopt.cpp", "hookstub.S"):
        text = (src / name).read_text(encoding="utf-8-sig")
        for inc in re.findall(r'^\s*(?:#\s*include|\.incbin|\.include)\s+"([^"]+)"', text, re.M):
            if not any((root / inc).is_file() for root in (src, shared)):
                missing.add(inc)
    if missing:
        raise ValueError(f"{src} 缺少构建输入：" + "、".join(sorted(missing)))

    compiler = compiler or os.environ.get("CXX")
    names = [compiler] if compiler else ["i686-w64-mingw32-g++", "g++"]
    cxx = next((p for n in names if (p := shutil.which(n))), None)
    if not cxx:
        raise ValueError("未找到 32 位 MinGW-w64 g++，请用 --cxx 指定编译器路径")
    cxx = str(Path(cxx).resolve())
    env = os.environ.copy()
    env["PATH"] = str(Path(cxx).parent) + os.pathsep + env.get("PATH", "")
    target = subprocess.check_output([cxx, "-dumpmachine"], text=True, env=env).strip()
    if not re.fullmatch(r"i[3-6]86-.*mingw32|mingw32", target):
        raise ValueError(f"编译器目标为 {target}，需要 i686-w64-mingw32")
    print(f"编译 {src}  [{target}]", flush=True)

    def run(*args):
        subprocess.run([cxx, *args], cwd=src, env=env, check=True)

    cpp, asm = stage / "pvzopt.o", stage / "hookstub.o"
    run("-O2", "-std=c++17", "-I", shared, "-c", "pvzopt.cpp", "-o", cpp)
    run("-Xassembler", f"-I{shared}", "-c", "hookstub.S", "-o", asm)
    run("-shared", "-o", stage / DLL, cpp, asm, "bass.def",
        "-lgdiplus", "-luser32", "-lgdi32", "-ldxguid", "-lddraw",
        "-static", "-static-libgcc", "-static-libstdc++")
    check_binary(stage / DLL)


def unpack_base(packer: dict, base: Path, dest: Path) -> dict[str, Path]:
    """为本次构建临时展开基础包。只允许包内的相对路径。"""
    check_file(base)
    try:
        _, data, entries, offset = packer["parse_pak"](base)
    except (IndexError, struct.error, UnicodeError) as exc:
        raise ValueError(f"无法解析基础包：{base}") from exc
    paths = {}
    for name, size, ft, _ in entries:
        rel = PureWindowsPath(name)
        if (not rel.parts or rel.anchor or ".." in rel.parts or ":" in name
                or rel.as_posix().casefold() in paths):
            raise ValueError(f"非法或重复的包内路径：{name}")
        path = dest.joinpath(*rel.parts)
        if not path.resolve().is_relative_to(dest):
            raise ValueError(f"包内路径越界：{name}")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data[offset:offset + size])
        offset += size
        if ft >= 116444736000000000:
            ns = (ft - 116444736000000000) * 100
            os.utime(path, ns=(ns, ns))
        paths[rel.as_posix().casefold()] = path
    return paths


def pack_resources(resources: Path, base: Path | None, output: Path) -> None:
    if not resources.is_dir():
        raise ValueError(f"资源目录不存在：{resources}")
    check_file(PACKER)
    packer = runpy.run_path(str(PACKER))
    with tempfile.TemporaryDirectory(prefix="leafvz-pak-") as tmp:
        stage = Path(tmp).resolve()
        paths = unpack_base(packer, base, stage) if base else {}
        seen = set()
        for file in resources.rglob("*"):
            if file.is_symlink() or file.resolve() != file:
                raise ValueError(f"资源目录中包含链接：{file}")
            if not file.is_file() or file.name.lower() == "thumbs.db":
                continue
            rel = file.relative_to(resources)
            key = rel.as_posix().casefold()
            if key in seen:
                raise ValueError(f"资源名称大小写冲突：{rel}")
            seen.add(key)
            target = paths.get(key, stage / rel)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(file, target)
        if not seen:
            raise ValueError(f"资源目录为空：{resources}")
        for key in ("properties/resources.xml", "properties/lawnstrings.txt"):
            if key not in paths and key not in seen:
                raise ValueError(f"缺少 {key}，仅有增量资源时需指定 --base-pak")
        packer["pack"](stage, output)
        packer["verify"](stage, output)


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source", type=Path, help="C++/汇编源码目录，默认 mod_source")
    p.add_argument("--cxx", help="32 位 MinGW-w64 g++ 可执行文件")
    p.add_argument("--resources", type=Path, help="完整资源目录，或配合 --base-pak 提供增量目录")
    p.add_argument("--base-pak", type=Path, help="被增量资源覆盖的基础包")
    p.add_argument("--from-game", action="store_true",
                   help="从 --game-file-dir 导入已有 DLL 和 PAK，不编译")
    add_game_dir(p, required=False)
    p.add_argument("--out-dir", type=Path, default=OUT, help="产物目录，默认 .out")
    args = p.parse_args()
    game = args.game_file_dir
    if args.from_game and game is None:
        p.error("--from-game 需要指定 --game-file-dir DIR")
    if game is not None and not args.from_game:
        p.error("--game-file-dir 仅用于 --from-game 导入成品")
    if args.from_game and (args.source or args.resources or args.base_pak or args.cxx):
        p.error("--from-game 不能与编译或资源打包参数组合")
    if args.base_pak and not args.resources:
        p.error("--base-pak 需要同时指定 --resources")
    if args.cxx and args.resources and not args.source:
        p.error("同时编译和打包时请指定 --source")
    out = args.out_dir.resolve()
    src = (args.source or SOURCE).resolve()
    if (out in (src, ROOT) or out.is_relative_to(SOURCE)
            or (game is not None and out.is_relative_to(game)) or (out / EXE).exists()
            or (out / "pvzopt.cpp").exists()):
        p.error("请使用独立的输出目录")
    if args.resources and out.is_relative_to(args.resources.resolve()):
        p.error("输出目录不能在资源目录内")
    if args.base_pak and args.base_pak.resolve() == out / PAK:
        p.error("请将基础包和产物分开存放")
    if game is not None:
        check_game(game)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".build-", dir=out) as tmp:
        stage = Path(tmp)
        if game is not None:
            print(f"导入现有成品（未编译）：{game}")
            for name in ARTIFACTS:
                shutil.copy2(game / name, stage / name)
        else:
            if args.source or not args.resources:
                compile_dll(src, stage, args.cxx)
            if args.resources:
                pack_resources(args.resources.resolve(), args.base_pak, stage / PAK)

        hashes = {n: sha256(stage / n) for n in ARTIFACTS if (stage / n).is_file()}
        manifest = {"mode": "import" if args.from_game else "build", "files": hashes}
        (stage / MANIFEST).write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        # 只发布本次成功的产物。最后替换清单，部署不会误选残留的文件。
        for name in [*hashes, MANIFEST]:
            (stage / name).replace(out / name)
            print(out / name)


if __name__ == "__main__":
    cli(main)
