# LeafVZ 工具脚本

本页的 Python 工具使用 Python 3.10+ 标准库。3.2.0-alpha 的 DLL 构建还需要 Windows PowerShell 和 32 位 MinGW-w64。以下命令在项目根目录执行，默认产物目录为 `.out/`。

| 脚本 | 用途 |
| --- | --- |
| [pack_achievements.py](pack_achievements.py) | 从开发输入重建包含成就的主包 |
| [stage_achievements.py](stage_achievements.py) | 创建只使用临时玩家的试玩副本 |
| [run_achievement_suite.py](run_achievement_suite.py) | 20 项成就实机测试 |
| [build.py](build.py) | 编译 `bass.dll`、打包 `main_el.pak` 或导入已有成品，生成 `leafvz-build.json` |
| [deploy.py](deploy.py) | 按构建清单预览、备份和部署，校验 SHA-256 |
| [zip_game.py](zip_game.py) | 将已部署的游戏打包为 ZIP |
| [keycontrol_24p.py](keycontrol_24p.py) | Windows 下预览泳池无尽二十四炮 P6-2I 计划，或监视波次倒计时 |
| [test_tools.py](test_tools.py) | 在临时游戏副本上测试部署、回滚及归档 |
| [_common.py](_common.py) | 共用路径、运行文件清单和 x86 格式检查 |

## 指定游戏目录

导入成品、部署、整包 ZIP 和测试都必须通过 `--game-file-dir` 指定已适配 LeafVZ 的游戏目录。请选择直接包含 `PlantsVsZombies.exe` 的文件夹，路径可以是绝对路径或相对于当前工作目录的路径。编译源码和打包资源无需指定游戏目录。

在 PowerShell 中将 `$game` 设为实际路径，后续示例复用该变量。测试只读原目录，在临时副本上执行。

```powershell
$game = 'D:\Games\LeafVZ'
python scripts/test_tools.py --game-file-dir "$game"
python scripts/zip_game.py --game-file-dir "$game"
```

在 Windows 上运行 `python scripts/keycontrol_24p.py --dry` 可预览二十四炮计划，无需启动游戏。原型的 `--run` 目前只监视倒计时，不会自动点击。

要把本地已安装的 DLL 和资源包复制到 `.out/`，可执行以下命令。导入不会编译源码，清单中标为 `import`。

```powershell
python scripts/build.py --from-game --game-file-dir "$game"
python scripts/deploy.py --game-file-dir "$game" --dry-run
```

## 编译 DLL

需要 **32 位 MinGW-w64 g++**，目标为 `i686-w64-mingw32`。可通过 `--cxx`、环境变量 `CXX` 或 `PATH` 指定。编译器同时处理 `pvzopt.cpp`、`hookstub.S` 和 `bass.def`。

```powershell
python scripts/build.py
python scripts/build.py --source mod_source/releases/alpha1.2.1 --out-dir .out/legacy
```

- 当前版本已包含 `showtext.bin` 和 `sbstrings.h`。先按[构建说明](../.docs/BUILD.md)准备东方大楷。编译当前源码时由 `build.ps1` 校验字体、链接 DLL，并按本地文件选择配乐。
- 第二条用于试编译 1.2.1-alpha 历史快照。子目录优先使用自己的嵌入文件，缺项再查 `mod_source/embedded/`。此快照不能替代已安装的 2.2.0-alpha，后者的完整源码尚未归档。
- `--source` 可指向其他完整源码目录。路径中有空格时加引号。

## 打包资源

`--resources` 指向资源目录，目录下直接放 `images/`、`properties/` 等。只给该参数时只构建 PAK。加上 `--source` 后同时编译 DLL。完整资源树必须包含 `properties/resources.xml` 和 `properties/LawnStrings.txt`。

```powershell
$resources = 'D:\LeafVZ-assets\resources'
python scripts/build.py --resources "$resources"
python scripts/build.py --source mod_source --resources "$resources"
```

已有基础包时，用 `--base-pak` 指定它，`--resources` 仅放需要新增或替换的文件。脚本在临时目录合并，复用项目的 `pack_main_el.py` 逐项校验。下面的历史示例需要自行指定原版资源包的位置。

```powershell
$base = 'D:\LeafVZ-assets\main.pak.bak'
python scripts/build.py --base-pak "$base" --resources mod_source/main_el-pak-20261219/pak-inputs --out-dir .out/legacy-pak
```

历史示例只含旧版资源。为当前版本做增量时，使用游戏目录的 `main_el.pak` 作为基础包。文件时间戳和遍历顺序会影响整包哈希。

## 部署

关闭游戏，确认本次构建成功，再预览和部署。

```powershell
python scripts/deploy.py --game-file-dir "$game" --dry-run
python scripts/deploy.py --game-file-dir "$game"
```

- 仅处理最近一次成功构建清单中的文件。若先单独编译再单独打包，最新清单只含 PAK。要部署两项请在同一次构建中指定两类输入。构建失败后不要部署上一份清单。
- `--out-dir` 选择产物目录。脚本不会修改 EXE、`bass_original.dll` 或存档。
- 内容相同时跳过。替换前将旧文件备份到产物目录下的 `backup/deploy-日期-时间-随机串/`。默认位于 `.out/backup/`，可用 `--backup-dir` 指定独立目录。替换失败时尝试回滚。要手动还原，将对应备份中的文件复制回游戏目录。
- 部署后启动游戏，核对日志中的版本、音频和改动内容。脚本不会启动游戏。

## 整包 ZIP

```powershell
python scripts/zip_game.py --game-file-dir "$game"
python scripts/zip_game.py --game-file-dir "$game" --output .out/LeafVZ-2.2.0-alpha.zip
```

打包来源是指定游戏目录的当前内容。默认生成 `.out/<游戏目录名>.zip`，保留同名顶层文件夹，校验通过后替换同名 ZIP。

只收录 `PlantsVsZombies.exe`、`bass.dll`、`bass_original.dll`、`main_el.pak` 和 `properties/` 下的 `partner.xml`、`partner.xml.sig`、`partner_logo.jpg`。存档、日志、缓存、备份和本地工具不入包。
