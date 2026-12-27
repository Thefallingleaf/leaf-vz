"""LeafVZ 本地构建、部署和归档共用的路径与检查。"""

import argparse
import hashlib
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / ".out"
MANIFEST = "leafvz-build.json"
DLL = "bass.dll"
PAK = "main_el.pak"
EXE = "PlantsVsZombies.exe"
ARTIFACTS = (DLL, PAK)
GAME_FILES = (
    EXE, DLL, "bass_original.dll", PAK,
    "properties/partner.xml", "properties/partner.xml.sig", "properties/partner_logo.jpg",
)


def game_file_dir(value: str) -> Path:
    if not value.strip():
        raise argparse.ArgumentTypeError("游戏目录不能为空")
    path = Path(value).expanduser().resolve()
    if not path.is_dir():
        raise argparse.ArgumentTypeError(f"游戏目录不存在：{path}")
    return path


def add_game_dir(parser: argparse.ArgumentParser, *, required: bool = True) -> None:
    parser.add_argument("--game-file-dir", metavar="DIR", type=game_file_dir,
                        required=required, help="包含 PlantsVsZombies.exe 的 LeafVZ 游戏目录")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def check_file(path: Path) -> None:
    if not path.is_file() or path.stat().st_size == 0:
        raise ValueError(f"文件不存在或为空：{path}")


def check_binary(path: Path) -> None:
    """仅检查文件格式与目标平台，不执行 EXE，也不加载 DLL。"""
    check_file(path)
    data = path.read_bytes()
    if len(data) < 64 or data[:2] != b"MZ":
        raise ValueError(f"无效的 Windows 二进制文件：{path}")
    pe = struct.unpack_from("<I", data, 60)[0]
    if (pe + 26 > len(data) or data[pe:pe + 6] != b"PE\0\0\x4c\x01"
            or data[pe + 24:pe + 26] != b"\x0b\x01"
            or bool(data[pe + 23] & 0x20) != (path.suffix.lower() == ".dll")):
        raise ValueError(f"需要 32 位 x86 的 {path.suffix} 文件：{path}")
    if path.name == DLL and b"bass_original." not in data:
        raise ValueError(f"{path} 缺少 LeafVZ 的音频转发标识")
    if path.name == EXE and b"main_el.pak\0" not in data:
        raise ValueError(f"{path} 未使用 main_el.pak，需先完成游戏适配")


def check_game(game: Path) -> None:
    for name in GAME_FILES:
        path = game / name
        if path.resolve() != path:
            raise ValueError(f"游戏文件路径不能经过链接：{path}")
        if path.suffix in (".dll", ".exe"):
            check_binary(path)
        else:
            check_file(path)


def cli(main) -> None:
    # Windows 重定向到管道时常用本机代码页，统一使用 UTF-8 输出中文。
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure") and not stream.isatty():
            stream.reconfigure(encoding="utf-8", errors="replace")
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as exc:
        sys.exit(f"错误：{exc}")
