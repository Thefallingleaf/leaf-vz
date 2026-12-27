"""在临时副本上检查三个命令，不启动游戏。"""

import argparse
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

from _common import (ARTIFACTS, DLL, GAME_FILES, MANIFEST, PAK,
                     add_game_dir, check_game, cli, sha256)
from deploy import deploy

SCRIPTS = Path(__file__).resolve().parent


class ToolsTest(unittest.TestCase):
    source_game: Path | None = None

    def setUp(self):
        if self.source_game is None:
            self.skipTest("请用 test_tools.py --game-file-dir DIR 指定游戏副本")
        tmp = tempfile.TemporaryDirectory(prefix="leafvz-test-")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.game = self.root / "测试 game"
        self.out = self.root / "out"
        self.backups = self.root / "backup"
        for name in GAME_FILES:
            target = self.game / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(self.source_game / name, target)

    def command(self, script, *args, success=True):
        result = subprocess.run(
            [sys.executable, "-B", SCRIPTS / script, *args], cwd=self.root,
            text=True, encoding="utf-8", capture_output=True,
        )
        self.assertEqual(result.returncode == 0, success, result.stdout + result.stderr)
        return result

    def test_game_dir_required(self):
        for command in (
            ("build.py", "--from-game", "--out-dir", self.out),
            ("deploy.py", "--dry-run", "--out-dir", self.out),
            ("zip_game.py", "--output", self.root / "missing.zip"),
        ):
            with self.subTest(command=command[0]):
                result = self.command(*command, success=False)
                self.assertEqual(result.returncode, 2)
                self.assertIn("--game-file-dir", result.stderr)
        self.assertFalse(self.out.exists())
        self.assertFalse((self.root / "missing.zip").exists())

    def test_deploy(self):
        self.command("build.py", "--from-game", "--game-file-dir", self.game, "--out-dir", self.out)
        args = ("--game-file-dir", self.game, "--out-dir", self.out, "--backup-dir", self.backups)
        self.command("deploy.py", *args)
        self.assertFalse(self.backups.exists())
        # 模拟目标与导入产物内容不同，保留文件头。
        for name in ARTIFACTS:
            with (self.game / name).open("ab") as stream:
                stream.write(b"old")
        before = {n: sha256(self.game / n) for n in GAME_FILES}
        self.command("deploy.py", *args, "--dry-run")
        self.assertFalse(self.backups.exists())
        self.assertEqual(before, {n: sha256(self.game / n) for n in GAME_FILES})

        original_replace = Path.replace

        def fail_second(src, dst):
            if dst == self.game / PAK:
                raise PermissionError("模拟第二个文件被占用")
            return original_replace(src, dst)

        with redirect_stdout(StringIO()), patch.object(Path, "replace", fail_second), self.assertRaises(PermissionError):
            deploy(self.out, self.game, self.backups, False)
        self.assertEqual(before, {n: sha256(self.game / n) for n in GAME_FILES})
        self.command("deploy.py", *args)
        for name in GAME_FILES:
            self.assertEqual(sha256(self.game / name), sha256(self.source_game / name))
        for name in ARTIFACTS:
            self.assertEqual([sha256(p) for p in self.backups.glob(f"*/{name}")], [before[name]] * 2)
        (self.out / DLL).write_bytes(b"broken")
        self.command("deploy.py", *args, success=False)
        self.assertEqual(sha256(self.game / DLL), sha256(self.source_game / DLL))

    def test_pack_and_zip(self):
        resources = self.root / "resources"
        (resources / "properties").mkdir(parents=True)
        for name in ("resources.xml", "LawnStrings.txt"):
            (resources / "properties" / name).write_bytes(b"test")
        self.command("build.py", "--resources", resources, "--out-dir", self.out)
        files = json.loads((self.out / MANIFEST).read_text(encoding="utf-8"))["files"]
        self.assertEqual(files, {PAK: sha256(self.out / PAK)})
        (self.out / DLL).write_bytes(b"stale")
        self.command("deploy.py", "--game-file-dir", self.game, "--out-dir", self.out)
        self.assertEqual(sha256(self.game / DLL), sha256(self.source_game / DLL))
        self.assertEqual(sha256(self.game / PAK), files[PAK])
        saved = list((self.out / "backup").glob(f"*/{PAK}"))
        self.assertEqual([sha256(p) for p in saved], [sha256(self.source_game / PAK)])
        (self.game / "userdata").mkdir()
        (self.game / "userdata" / "save.dat").touch()
        (self.game / "bass_mod.log").touch()
        target = self.root / "test.zip"
        self.command("zip_game.py", "--game-file-dir", self.game, "--output", target)
        with ZipFile(target) as z:
            self.assertEqual(z.namelist(), [f"{self.game.name}/{name}" for name in GAME_FILES])
            for name in GAME_FILES:
                self.assertEqual(z.read(f"{self.game.name}/{name}"), (self.game / name).read_bytes())


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    add_game_dir(parser)
    args, unittest_args = parser.parse_known_args()
    check_game(args.game_file_dir)
    ToolsTest.source_game = args.game_file_dir
    unittest.main(argv=[sys.argv[0], *unittest_args])


if __name__ == "__main__":
    cli(main)
