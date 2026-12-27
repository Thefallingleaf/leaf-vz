"""将已部署游戏的七个运行文件打包，保留顶层目录名。"""

import argparse
from pathlib import Path
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile

from _common import GAME_FILES, OUT, add_game_dir, check_game, cli, sha256


def package(game: Path, output: Path) -> None:
    check_game(game)
    if output.suffix.lower() != ".zip" or output.is_relative_to(game):
        raise ValueError("输出必须是游戏目录外的 .zip 文件")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent, prefix=".package-") as tmp:
        archive = Path(tmp) / "game.zip"
        # 保留固定清单，运行时新生成的存档、日志和缓存均不随包分发。
        with ZipFile(archive, "w", compression=ZIP_DEFLATED, strict_timestamps=False) as z:
            for name in GAME_FILES:
                z.write(game / name, f"{game.name}/{name}")
        with ZipFile(archive) as z:
            if z.namelist() != [f"{game.name}/{n}" for n in GAME_FILES] or z.testzip():
                raise ValueError("ZIP 目录或 CRC 校验失败")
        archive.replace(output)
    print(f"{output}  ({len(GAME_FILES)} 个文件)\nSHA-256  {sha256(output)}")


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__)
    add_game_dir(p)
    p.add_argument("--output", type=Path, help="ZIP 路径，默认 .out/<游戏目录名>.zip")
    args = p.parse_args()
    game = args.game_file_dir
    package(game, (args.output or OUT / f"{game.name}.zip").resolve())


if __name__ == "__main__":
    cli(main)
