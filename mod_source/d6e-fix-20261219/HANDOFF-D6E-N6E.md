# LeafVZ D6E / N6E 背景与自由存档管理器修复（原 pak 资源校正版）

> 2026-12-19 后续更新：最终安装已改为单 `main_el.pak` 模式，游戏从 `main_el.pak` 加载；原六类 loose 资源目录、loose `properties/resources.xml` 与 `LawnStrings.txt` 已移出游戏根目录，`main.pak` 仍不存在，`main.pak.bak` 保留为原版 pak 备份，`PlantsVsZombies.exe` 的 `main.pak` 字面量已改为 `main_el.pak`。当前最终布局、exe 补丁与验证见稳定技能 `pvz-mod-alpha2-1-0-stable`（归档目录 `%USERPROFILE%\.dsh\skills\pvz-mod-alpha2-1-0-stable\`）和 `..\main_el-pak-20261219\HANDOFF-MAIN-EL-PAK.md`；回退步骤见 `pvz-mod-nativescreen-stable\ROLLBACK.md`。本文件保留为 loose 资源阶段记录。

日期：2026-12-19  
工作版本：`alpha2.0.0.2-dev`（尚未冻结）  
最终 DLL SHA256：`08BB3B55880DE97E59271010E9FE01EBECF2C8997A648E24E6BC085E7112AB14`

冻结的 `alpha2.0.0.1` 未改动：
`%USERPROFILE%\.dsh\skills\pvz-mod-alpha2.0.0.1-stable\refs\bass.dll`
SHA256 `EC41E0A529064D259E1726F7A3E864273E4F57016B1631FA7D63BF1B8B090E00`。

## 1. 根因

1. **背景资源清单缺 BACKGROUND7/8**
   - 5077 的 `properties/resources.xml` 与基础游戏资源清单相比只多两行：
     ```xml
     <Image id="BACKGROUND7" path="background7" />
     <Image id="BACKGROUND8" path="background8" />
     ```
   - 5077 同时带有 `images/background7.jpg`、`images/background8.jpg`。
   - 基础 `main.pak` 里的清单没有这两项。基础引擎在 `main.pak` 存在时使用 pak 内清单，不读取松散的 `properties/resources.xml`；因此 `IMAGE_BACKGROUND7/8` 未注册，`ImportImages` 钩子加载它们时抛 C++ 异常，界面表现为 Fatal Error。
   - 只把图片放进 `images/` 或在 `properties/resources.xml` 中加条目、但保留 `main.pak`，不足以生效（已实测仍会异常）。
2. **只有背景图不够**
   - 5077 的 A/B 背景（UI 索引 10/11，内部枚举 A=0x0A、B=0x0B）还需要整套 5077 背景引擎分支钩子：6 行几何、死亡遮罩、夜晚/雾行为、初始墓碑、巨大波墓碑、僵尸进入/裁剪等。
3. **管理器 Screen 生命周期**
   - 旧实现用 `app[0x134](0x64)` 手动移除 manager Screen，然后重建 ChallengeScreen。在真实安装上会间歇出现：
     - 管理器关闭阶段主线程卡在 `ntdll` 的 HeapFree（渲染/Widget 清理未完成）；
     - 或 `StartChallenge` 之后访问已移除 manager Screen 的 SRWLock，触发 `RtlReleaseSRWLockShared` 访问冲突。
   - 5077 原生 `New_SelectBoard` 使用的是 manager Screen 自己的模态等待：
     - `Screen::WaitForResult(kill=1)`（exe `0x540FB0`）
     - `Screen::SetResult`（exe `0x541040`，ECX = screen+0x88）
     - Create/Load 结果 `1001`，Close 结果 `1000`。
4. **此前修复的资源来源错误（2026-12-19 发现并更正）**
   - 最初部署时误用了 `PvZ_Tools_v2.6.0\63063904`（`pak\红\main.pak` 的解包数据）作为基础松散资源。
   - 红版与 5077/原版基础资源差异：63 张 images、208 个 reanim、250 个 compiled、1 个 particles 不同，另有 2 个额外 reanim 文件。
   - 现已改为 `PvZ_Tools_v2.6.0\6b259971`（`pak\原\main.pak` 的解包数据），并将原版文件名大小写一起对齐。
   - 逐文件核对见本目录 `RESOURCE-SOURCE-VERIFICATION.md`。

## 2. 已实施的修复

### 2.1 安装资源（松散资源模式，已改用原版）

- 游戏安装仍为松散资源模式（为让引擎读取包含 BACKGROUND7/8 的松散清单）：
  - `main.pak` 保留为 `main.pak.bak`（其 SHA256 与 `pak\原\main.pak` 相同，均为 `437AC2F28F26A40B957360D6A78F4C7C6D29DBBB210C4DDC58156B04D99FBB35`）。
- 基础资源现已全部来自 `PvZ_Tools_v2.6.0\6b259971`（`pak\原\main.pak` 解包）：
  - `images` 271 张基础图 + 5077 `background7.jpg`、`background8.jpg` = 273 张
  - `compiled` 250、`data` 42、`particles` 79、`reanim` 1599、`sounds` 170
  - `properties/LawnStrings.txt` 使用原版
- `properties/resources.xml`：基础清单 + BACKGROUND7/8 两行（与 5077 清单一致；基础清单与 `6b259971` 的 resources.xml 相同）。
- 与原版核对结果：
  - `6b259971` 的基础 images/reanim/compiled/data/particles/sounds 与 5077 自带基础资源逐文件 SHA256 完全一致；5077 只额外多两张六行背景图。
  - 游戏根目录基础文件与 `6b259971` 内容差异为 0；images 只额外保留 `background7.jpg`、`background8.jpg`。
  - `63063904`（红）的资源已从游戏根目录全部替换；它仍保留在 PvZ_Tools 目录中仅作对照，不再用于游戏。
  - 原版/红版 `pak\原\main.pak`、`pak\红\main.pak` 文件本身均未修改。
- 快照目录附带本次使用的 `resources.xml`、`background7.jpg`、`background8.jpg`、`LawnStrings-original.txt` 以及 `RESOURCE-SOURCE-VERIFICATION.md`。
- 未改动 `PlantsVsZombies.exe`、注册表、用户存档。

### 2.2 D6E/N6E 背景代码

`pvzopt.cpp` 已加入：

- `0x40A576` Background_Init：Create 启动时用 `g_esCreateBgActive` + `g_esBgChoice` 设置 board 背景 0..0x0B；普通启动回退原映射。
- `0x47D963` ImportImages：启动时加载 `IMAGE_BACKGROUND7/8`，存入 `g_sbBgExtraImages[2]`。
- `0x4162CC` DefineMoreBackground：A/B 使用 extra image；其余仍走原 0..9 分支。
- 5077 A/B 全部分支钩子：`0x40A64B`、`0x41C0A2`、`0x41C5F6`、`0x41C7BD`、`0x439424`、`0x417D2B`、`0x417CB8`、`0x41C016`、`0x41CC9B`、`0x413A81`、`0x45DE90`、`0x41CCC4`、`0x426943`、`0x40A89E`、`0x5347D7`、`0x5348E8`、`0x53406E`、`0x40A3F5` 等。A/B 按 5077 规则分别映射到 Day/Pool/Night/Fog 的对应分支。
- `FixBgForMode`：Create 期间与当前 board 已是 10/11 时不覆盖；保留原 Moon 模式（5/6/8）行为。
- `TickMoon`：背景识别范围放宽到 0..11，并移除旧的强制写 0x5D8..0x5EC 六行类型 hack（改由 5077 `0x40A64B` 钩子处理）。
- 默认 Day Create 的 board 背景也已修正为 0（之前的 0 返回值哨兵会导致保留默认 Pool bg=2）。

### 2.3 管理器生命周期（改为 5077 模态流程）

- `ModeNote seq=74` 打开管理器后，通过 `WM_APP+0x56` 在消息循环中调用 `0x540FB0` 的 `WaitForResult(kill=1)`。
- Create/Load：
  - 不再直接强杀 manager Screen；
  - `EsPrepareStart()` 只准备待启动状态，然后 `SetResult(1001)`；
  - `WaitForResult` 移除 Screen 并返回 1001 后，恢复旧 focus，再调用 `StartChallenge`（不再使用旧的 120ms `WM_TIMER 0x5B57` 启动路径）。
- Close（列表页）：
  - 点击后通过 `WM_APP+0x55` 延迟设置 `SetResult(1000)`，让 WidgetManager 先完成 MouseUp 处理；
  - `WaitForResult` 返回后，用 120ms 定时器（`WM_TIMER 0x5B58`）重建并聚焦 ChallengeScreen。立即重建或只延迟一个消息会崩溃，定时器等正常帧循环后稳定。
- 旧的 `SbCloseManager` 直接关闭路径仍留给旧的非模态流程；原生 5077 管理器不再走它。

## 3. 最终验证（真实安装，已改用原版资源）

最终 DLL = `08BB3B55880DE97E59271010E9FE01EBECF2C8997A648E24E6BC085E7112AB14`

- 管理器 List 页、Create 页：原版贴图与文字正常显示（`real_original_manager_list.png`、`real_original_create_page.png`）。
- 用户原始 D6E 配置复现（测试名 T47，未动用户存档 1）：
  - `flags=1002, sun=50, bg=10, mower=0, rake=0, gold=0, unlim=1, grave=1, fog=1, zombies=1`
  - 结果：`prepare new` → `modal wait returned 1001` → `start new` → `StartChallenge returned` → `board bg=10`；界面显示 6 行白天背景、9990 阳光、所选 Pogo 僵尸；无 crash，进程 Responding。
- N6E（T48）：
  - `bg=11` → `StartChallenge returned` → `board bg=11`；6 行夜晚背景；无 crash。
- Close（列表页）：
  - 模态返回 1000，120ms 定时器重建 ChallengeScreen；`real_original_close_survival.png`；无 crash；随后可重新 Advanced 打开管理器。
- Load 只读存档 1111：
  - 模态返回 1001，`StartChallenge returned board ... bg=2`；`real_original_load1111.png`；无 crash；
  - `1111.dat` SHA256 前后均为 `EB2A505C38DA99E6B4D2E5323C4B4CE067E3B09D4DBF86DD7EC20F23F7163391`，未修改。
- 运行期间无 `crash.txt`，所有检查进程 Responding=True。
- 测试中游戏自动保存的 `T48.dat` 已删除；`userdata\endless` 最终只有用户原有的 `1.dat`、`1111.dat`，哈希未变。
- 资源核对：
  - 游戏根目录基础资源与 `6b259971` 内容差异为 0；images 只需要额外两张六行背景图。
  - 6b（原）与 5077 自带基础资源逐文件一致；630（红）的差异已记录在 `RESOURCE-SOURCE-VERIFICATION.md`。
- 同一 DLL 在资源校正前（红贴图阶段）也验证过 T45 D6E 配置、T46 N6E、Close/reopen、Load 1111；资源替换不改 DLL，最终验证以原版资源下的 T47/T48/Close/Load 为准。
- 证据截图在本目录 `screenshots/`：
  - `real_original_manager_list.png`
  - `real_original_create_page.png`
  - `real_original_userconfig_board.png`（T47 D6E 用户配置）
  - `real_original_final_n6e_t48.png`（T48 N6E）
  - `real_original_close_survival.png`（Close 后 Survival）
  - `real_original_load1111.png`（Load 1111）
- 最终真实日志：
  - `verification-real-n6e.log`（T48 N6E）
  - `verification-original-close-load.log`（Close/reopen/Load 1111）

## 4. 安装与回退

- 修复前的真实安装备份（含原始 `main.pak`、alpha2.0.0.1 `bass.dll`、properties、images、日志）：
  `%USERPROFILE%\AppData\Local\Temp\pvz_sens_build\backup\real-install-pre-d6e-deploy-20261219-050213`
- 资源替换前的根目录 properties 备份（当时仍是红版贴图；完整红版资源树仍在 `63063904` 缓存中）：
  `%USERPROFILE%\AppData\Local\Temp\pvz_sens_build\backup\pre-original-resource-swap-20261219-053723`
- 冻结 alpha2.0.0.1：`%USERPROFILE%\.dsh\skills\pvz-mod-alpha2.0.0.1-stable\`
- 最终构建快照：本目录（源码、DLL、resources.xml、背景图、原版 LawnStrings、截图、日志、核对报告）。
- 原版资源来源：`PvZ_Tools_v2.6.0\6b259971`（`pak\原\main.pak` 解包）；错误来源 `PvZ_Tools_v2.6.0\63063904`（`pak\红\main.pak` 解包）不再用于游戏。
- 回退到原 `main.pak` 模式：
  1. 用备份或冻结 alpha2.0.0.1 的 `bass.dll` 覆盖游戏根 `bass.dll`；
  2. 将 `main.pak.bak` 改回 `main.pak`；
  3. 松散资源目录（images/compiled/data/particles/reanim/sounds）和 `properties/resources.xml`、`LawnStrings.txt` 可保留（pak 模式下不会使用）或删除。
- 注意：当前修复 DLL 依赖松散清单中的 BACKGROUND7/8；如果把 `main.pak` 恢复回来继续使用当前 DLL，D6E/N6E 背景会重新无法加载。若以后要回到单 pak 分发，需要把原版基础资源、两张背景图和 resources.xml 两项重新写进重打包后的 main.pak。

## 5. 版本状态

- 当前工作版本串为 `alpha2.0.0.2-dev`，未创建新冻结技能，也未覆盖 alpha2.0.0.1 冻结。
- 如需冻结，请指定新版本名（例如 `alpha2.0.0.2`），再基于本目录生成新的 stable skill；不要把内容写回 alpha2.0.0.1 的 refs。
