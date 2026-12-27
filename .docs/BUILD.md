# 在 Windows 上编译 LeafVZ 3.2.0-alpha

在仓库根目录打开 PowerShell。准备 Python 3.10 或更高版本，以及含 `gcc.exe`、`g++.exe` 的 32 位 i686 MinGW-w64 工具链。

1. 下载[东方大楷官方压缩包](https://fonts.alibabadesign.com/AlimamaDongFangDaKai.zip)。将下面示例中的路径换成本地路径。脚本校验原始字体及许可文件后写入 `mod_source/embedded/`。
2. 如需嵌入自备的 MP3，在编译前按下表放到同一目录。没有对应文件的场景使用游戏原声。
3. 编译 DLL，输出为 `mod_source/build/bass.dll`。

```powershell
python .\scripts\prepare_yankai.py .\AlimamaDongFangDaKai.zip
.\scripts\build.ps1 -ToolchainBin "D:\mingw32\bin"
```

| MP3 | 场景 |
| --- | --- |
| `menu43.mp3` | 4:3 拉伸的菜单与花园 |
| `pre.mp3`、`fle.mp3` | 水陆反转、洪水 |
| `d6e.mp3`、`n6e.mp3` | 白天六行、夜晚六行 |
| `r6e.mp3`、`m6e.mp3`、`mg6e.mp3` | 屋顶六行、月夜六行、蘑菇园六行 |

脚本以 `mod_source/` 为汇编工作目录，使用仓库里的 `embedded/showtext.bin` 和 `embedded/sbstrings.h`。请保留 PE32 基址 `0x63340000`、`-lshell32`、`-lshlwapi` 和静态运行库选项。也可以使用 [Python 入口](../scripts/INDEX.md) 将编译结果放在 `.out/`。

源码树省略了游戏本体、字体 TTF 和独立音乐文件。运行时需要同版本的 EXE、`bass_original.dll`、双语 `main_el.pak` 和字库。要直接游玩，请下载 Releases 中的 Windows 免安装包。旧版资源打包脚本和源码快照仅供查阅。

## 成就资源与验证

普通玩家直接使用本版免安装包中的 `main_el.pak`。运行时只读 EXE 旁的主包。原有 2,507 项与新增 27 项分目录存放。模组更新时请保持 DLL 和主包配套，勿用旧主包覆盖。源代码仓库不附带游戏资源。

如需复建，准备本地 3.1.2-alpha 双语主包和 1073 中文资源输入。两个输入都按 SHA256 校验，输出到新目录，路径用自己的本机路径代替。已有本版合并主包时可跳过第一步。

```powershell
python scripts/pack_achievements.py $basePak $gotyPak --out build/ach-merged
python scripts/run_achievement_suite.py build/ach-merged/main_el.pak --runtime $game
```

`$game` 指向完整解压的 LeafVZ 目录。套件在新的隔离目录启动 13 次，自动点击测试窗口并使用合成档案。不要把测试 DLL 用于日常游玩或发布。
