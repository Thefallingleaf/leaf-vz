"""将最近一次成功构建的 DLL 或 PAK 部署到 LeafVZ 游戏目录。"""

import argparse
import json
from pathlib import Path
import shutil
import tempfile
from datetime import datetime

from _common import (ARTIFACTS, DLL, MANIFEST, OUT, add_game_dir, check_binary,
                     check_file, check_game, cli, sha256)


def read_build(out: Path) -> dict[str, str]:
    manifest = out / MANIFEST
    check_file(manifest)
    info = json.loads(manifest.read_text(encoding="utf-8"))
    files = info.get("files") if isinstance(info, dict) else None
    if not isinstance(files, dict) or not files or not set(files).issubset(ARTIFACTS):
        raise ValueError(f"构建清单无效：{manifest}")
    for name, expected in files.items():
        path = out / name
        check_file(path)
        if path.resolve() != path or sha256(path) != expected:
            raise ValueError(f"产物与清单不符，请重新构建：{path}")
        if name == DLL:
            check_binary(path)
    if info.get("mode") == "import":
        print("来源为已导入的游戏成品。")
    return files


def deploy(out: Path, game: Path, backups: Path, dry_run: bool) -> None:
    check_game(game)
    if out.is_relative_to(game) or backups.is_relative_to(game):
        raise ValueError("构建目录必须与游戏目录分开，备份必须位于游戏目录外")
    files = read_build(out)
    current = {name: sha256(game / name) for name in files}
    changes = [n for n in files if files[n] != current[n]]
    for name in files:
        print(f"{'更新' if name in changes else '跳过，内容相同'}  {game / name}")
    if dry_run or not changes:
        return

    # 先验证全部备份和待部署文件。替换文件和回滚均在目标文件系统内进行。
    backups.mkdir(parents=True, exist_ok=True)
    backup = Path(tempfile.mkdtemp(prefix=datetime.now().strftime("deploy-%Y%m%d-%H%M%S-"),
                                   dir=backups))
    print(f"备份：{backup}")
    with tempfile.TemporaryDirectory(dir=game, prefix=".deploy-") as tmp:
        stage = Path(tmp)
        for name in changes:
            shutil.copy2(game / name, backup / name)
            shutil.copy2(out / name, stage / name)
            if sha256(backup / name) != current[name] or sha256(stage / name) != files[name]:
                raise ValueError(f"复制期间文件发生变化：{name}")
        replaced = []
        try:
            for name in changes:
                if sha256(game / name) != current[name]:
                    raise ValueError(f"部署期间目标已变化：{name}")
                (stage / name).replace(game / name)
                replaced.append(name)
                if sha256(game / name) != files[name]:
                    raise ValueError(f"部署后校验失败：{name}")
        except (OSError, ValueError, KeyboardInterrupt):
            for name in reversed(replaced):
                shutil.copy2(backup / name, stage / name)
                (stage / name).replace(game / name)
            raise
    print("部署完成，SHA-256 校验通过。")


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out-dir", type=Path, default=OUT, help="构建产物目录，默认 .out")
    add_game_dir(p)
    p.add_argument("--backup-dir", type=Path, help="备份位置，默认使用产物目录下的 backup/")
    p.add_argument("--dry-run", action="store_true", help="仅核对文件并预览，不写入")
    args = p.parse_args()
    out = args.out_dir.resolve()
    backups = (args.backup_dir or out / "backup").resolve()
    deploy(out, args.game_file_dir, backups, args.dry_run)


if __name__ == "__main__":
    cli(main)
