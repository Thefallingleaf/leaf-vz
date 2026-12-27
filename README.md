# LeafVZ

LeafVZ 是基于《植物大战僵尸》英文版 1.0.0.1051 的双语模组。通关后可以挑战随机场地的冒险 6-x，或在 11 个新增无尽场地中练习阵型、保存进度。

本版新增 20 项成就。点击主菜单左下角石座打开双语成就页。资源已并入主包，无需安装年度版。

## 下载 3.2.0-alpha

1. 打开仓库的 [Releases → 3.2.0-alpha](https://github.com/Thefallingleaf/leaf-vz/releases/tag/3.2.0-alpha)，在 **Assets** 中下载 `LeafVZ-3.2.0-alpha-Windows.zip`。GitHub 自动生成的 `Source code` 只含源码。
2. 关闭游戏，备份已有存档。完整解压到新文件夹，双击 `PlantsVsZombies.exe`。主菜单墓碑应显示 `LeafVZ 3.2.0-alpha`。
3. 在 **OPTIONS → LANGUAGE** 选择简体中文，点击 **OK** 生效。

[快速上手](.docs/QUICK_START.txt) · [本版更新和文件校验](.docs/version/3.2.0-alpha.md) · [构建说明](.docs/BUILD.md) · [脚本索引](scripts/INDEX.md)

本版为水陆反转、洪水和五个六行场地加入独立战斗配乐。想听《三重潮汐》V2，可以从隐藏关卡进入水陆反转，选好卡后开战。普通泳池仍然播放原版音乐。

## 游玩指南

### 第一次进游戏

1. 打开 `OPTIONS`，拖动 `MOUSE` 滑块调整灵敏度，也可以在数字框里输入倍率。
2. 窗口模式下，用 `WIN RATIO` 选宽高比，用 `PIXEL` 选窗口高度。想全屏就勾选 `Full Screen`。
3. 选择 `Adventure → Amateur` 开始普通冒险。收集阳光，种下向日葵和豌豆射手，守住房子。想玩小游戏可以直接选 `Mini-Games`。

获得银向日葵后，在「选项 → 调试设置」勾选「高级暂停」。关卡中按空格暂停，再按一次继续。按 `Ctrl` 可在正常速度和 0.25 倍速之间切换。

### 挑战冒险 6-x

拿到**金向日葵**后，选择 `Adventure → Advanced`。从 6-1 开始，每关从 16 个场地中随机抽取一个，戴夫重新挑选 3 张卡。每关 40 波，共 4 旗。再次进入时自动续关，普通冒险进度单独保存。

### 解锁生存无尽

完成 `Survival` 的 5 个普通关卡和 5 个 Hard 关卡，拿齐 **10/10 奖杯**，即可解锁下表中的入口和 `Limbo Page` 上的小游戏。未解锁的卡片显示 `?`。

| 页面 | 位置 | 从左到右 |
| --- | --- | --- |
| `Survival` | 第 3 行 | 白天、夜晚、泳池、浓雾、屋顶 |
| `Survival` | 第 4 行 | 月夜、水族馆、蘑菇园、禅境花园、自由存档 |
| `Mini-Games` 第 3 页（`Limbo Page`） | 第 3 行最后两格 | 六行白天、六行夜晚 |
| `Limbo Page` | 第 4 行 | 六行屋顶、六行月夜、洪水、水陆反转、六行蘑菇园 |

`Flood` 的前五路都是水，`Pool-Reversed` 的上下各两路是水，中间两路是陆地。选好场地后，挑选 10 张植物卡，点击 `LET'S ROCK!` 开局。

### 创建和读取自由存档

拿齐生存奖杯后，点击 `Survival` 第 4 行第 5 列的 `Advanced...`。

1. 点击 `Create A New Save...`，填写存档名，从 17 个背景中选择场地。
2. 设置起始旗数、阳光和僵尸种类，滚动到底部，点击 `Create` 开局。
3. 保存退出后，回到同一列表，点击存档旁的 `Load` 继续。

想玩六行场地，找名称带 `-6Rows` 的选项。`Day`、`Night`、`Roof`、`Moon`、`Mush Garden` 分别对应白天、夜晚、屋顶、月夜和蘑菇园。

自由存档保存在 `userdata\endless`，与直接从关卡进入时的存档分开。同一场地可以用不同名称保存多局。

### 找到隐藏小游戏 Squirrel

拿齐生存奖杯后，打开 `Mini-Games → Limbo Page`，点击第 2 行第 3 列的 `Squirrel`。用铲子挖开坚果，找出 7 只松鼠。松鼠移动时不可见。

[版本记录](.docs/version/AGENTS.md)
