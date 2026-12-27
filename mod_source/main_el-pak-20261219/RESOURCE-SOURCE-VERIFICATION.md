# 资源来源核对（原 pak / 红 pak）

日期：2026-12-19  
核对方式：对 PvZ_Tools 解包缓存与 5077 基础资源逐文件做 SHA256 比较。

## 来源

- **错误来源（已从游戏根目录全部替换）**
  - `PvZ_Tools_v2.6.0\63063904`，即 `pak\红\main.pak` 的解包数据。
- **当前来源（正确）**
  - `PvZ_Tools_v2.6.0\6b259971`，即 `pak\原\main.pak` 的解包数据。
- `main.pak.bak` 与 `pak\原\main.pak` 完全相同：
  - SHA256 `437AC2F28F26A40B957360D6A78F4C7C6D29DBBB210C4DDC58156B04D99FBB35`

## 逐目录比较结果

### 6b259971（原） vs 5077 自带基础资源
- images：5077 的 273 张 = 原版 271 张 + `background7.jpg`、`background8.jpg`；271 张基础图全部 SHA256 相同。
- reanim：1599/1599 全部相同。
- compiled：250/250 全部相同。
- data：42/42 全部相同。
- particles：79/79 全部相同。
- sounds：170/170 全部相同。

结论：`6b259971` 就是原版基础资源集，和 5077 自带的基础资源完全一致；5077 只额外增加了两张六行背景图。

### 63063904（红） vs 5077 自带基础资源
- images：271 张基础图中 63 张不同。
- reanim：共有 208 个文件内容不同；多出 2 个 Starfruit 文件（`Starfruit_body1.png`、`Starfruit_eyes1_conew1.png`），并存在 2 组 Pumpkin 文件大小写命名差异。
- compiled：250/250 全部不同。
- particles：1 个不同（`ZombiePogo.png`）。
- data / sounds：相同。

结论：`63063904` 是红版贴图/粒子变体，不能用于原版还原。

## 修正后的游戏根目录

- images：273（原版 271 + 5077 `background7.jpg`、`background8.jpg`）
- compiled：250
- data：42
- particles：79
- reanim：1599
- sounds：170
- 与原版 `6b259971` 比较：所有基础文件内容差异数为 0；images 只额外存在两张六行背景图；reanim 的 Pumpkin 文件名大小写已按原版修正为 `pumpkin_damage1.png`、`Pumpkin_damage2.png`。
- `properties/LawnStrings.txt`：改用原版，SHA256 `6A986C359B8BA7355A94A432B53964DF13268D7CA609D325CCD2FFF2183E2E88`
- `properties/resources.xml`：基础清单 + `BACKGROUND7/8` 两行（与 5077 清单相同），SHA256 `E093DC8DB9BBA786826F0AB7F2119C2647535FEE50E80C912989A592BFAB8CCF`
- `main.pak`：不存在；`main.pak.bak` 为原版 pak（见上）。
- 原版 `pak\原\main.pak` 和红版 `pak\红\main.pak` 本身均未被修改；`63063904` 缓存保留在工具目录中，仅用于对照，不再用于游戏。

## 修正后的真实安装验证

- 管理器 List 页、Create 页：原版贴图与文字正常显示。
- D6E 用户配置复现（T47）：flags=1002，bg=10，mower=0，rake=0，gold=0，unlim=1，grave=1，fog=1，zombies=1；成功进入 6 行白天背景、9990 阳光、所选 Pogo 僵尸的选卡界面；无 crash。
- N6E（T48）：bg=11，成功进入 6 行夜晚背景选卡界面；无 crash。
- Close：模态返回 1000，120ms 定时器重建 ChallengeScreen；无 crash。
- Load 1111：模态返回 1001，board bg=2；无 crash；`1111.dat` SHA256 前后均为 `EB2A505C38DA99E6B4D2E5323C4B4CE067E3B09D4DBF86DD7EC20F23F7163391`。
- 测试中游戏自动保存的 `T48.dat` 已删除；`userdata\endless` 最终只有用户原有的 `1.dat`、`1111.dat`，哈希未变。
