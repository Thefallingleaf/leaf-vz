> 本文是 2.2.0-alpha 的历史手册。3.1.2-alpha 请阅读[快捷指南](../.docs/QUICK_START.txt)和[版本说明](../.docs/version/3.1.2-alpha.md)。

# LeafVZ

植物大战僵尸 1.0.0.1051（原版 exe）插件 —— **LeafVZ**。

> 当前稳定版：**alpha2.2.0**（2026-12-20，冒险模式 6-x、AQE/FE 修复、每关随机地图与 Dave 卡），DSH 技能名 `pvz-mod-alpha2-2-0-stable`。
> **安装（alpha2.2.0）**：游戏根目录包含 `bass.dll`（`8F37B112…`，1,819,032 字节）、`main_el.pak`（`95E211BD…`，28,763,337 字节，2,420 条目，含 R6E/M6E/FLE/PRE/MG6E 背景）和已做12字节文件名补丁的 `PlantsVsZombies.exe`；原版 `main.pak` 保留为 `main.pak.bak`；原版 exe 备份为 `PlantsVsZombies.exe.original`。`images/compiled/data/particles/reanim/sounds` 与松散 `properties/resources.xml`/`LawnStrings.txt` 不再位于游戏根目录；`properties` 下只保留 partner 文件。本版只替换 `bass.dll`。
> **exe 补丁**：引擎在 `bass.dll` 加载之前就读取主 pak，故从 alpha2.1.0 起将 exe 内唯一一处 `main.pak` 字符串改为 `main_el.pak`（文件偏移 `0x2712A8`，12 字节；其余 exe 未改）。alpha2.0.0.1 及更早版本不修改 exe、只注入 `bass.dll`。
> **解锁规则（alpha2.1.0.1 起，alpha2.1.2.2 布局调整）**：`SURVIVAL` 页第3行 DE/NE/PE/FE/RE、第4行 ME/AQE/MGE/ZGE/Advanced，以及 `Limbo Page` 上的 R6E、M6E、FLE、PRE、MG6E、D6E/N6E 与全部小游戏，只在完成5个普通 + 5个 Hard 共10个非无尽 Survival 模式后解锁；未完成时入口显示 `?`、不可进入。page0 上已有旗数的禁用卡只显示 `?`+旗数而不显示大挂锁；records=0 的卡显示 `?`+原生挂锁（page2 仍强制挂锁；R6E/M6E/FLE/PRE/MG6E 的9/10锁定/10/10解锁已用 user4 验证）。
> **本版新增（alpha2.2.0）**：在原版 Adventure 入口增加原生 Suburban Almanac 双选页（`Select your adventure`、`Amateur`、`Advanced`），Advanced 以金向日葵解锁并进入冒险模式 6-x。6-x 从 6-1 无限递增，场地与 3 张 Dave 卡每关重新随机，每关 40 波/4 旗，出怪类型范围按对应场地无尽模式但密度沿用冒险；修复 6-x 与现有 AQE 的出怪/舞王行问题，以及 6-x FE 的浓雾显示；删除 New Run/Continue 选择页。本版只替换 `bass.dll`（`8F37B112…`，1,819,032 字节），`main_el.pak` 与 exe 不变。
> **背景呈现说明**：AQE/MGE 与温室（主菜单 Zen Garden 和 ZGE）使用引擎普通 1400×600 分支（x=-220）；只有主菜单 Zen Garden 的 Aquarium / Mushroom Garden 场景从源图第334像素开始显示（x=-333）。可见宽度按当前窗口宽高比决定。R6E 使用 `IMAGE_R6E_BACKGROUND`（`images\R6E_background.png`，1400×600），仅在 mode7+背景4时替换原版背景4；M6E 使用 `IMAGE_M6E_BACKGROUND`（`images\M6E_background.jpg`，1400×600），仅在 mode8+背景5时替换原版背景5；FLE 使用 `IMAGE_FLE_BACKGROUND`（`images\FLE_background.jpg`，1400×600），仅在 mode9+背景2时替换原版 Pool 背景，并在 2.1.3.6 由纵向拉伸的 stock Pool 水面/焦散网格覆盖五路水域；PRE 使用 `IMAGE_PRE_BACKGROUND`（`images\PRE_background.png`，1400×600），仅在 mode10+背景2时替换，并把水面动效分别偏移到上下两片水池；MG6E 使用 `IMAGE_MG6E_BACKGROUND`（`images\MG6E_background.jpg`，1400×600），仅在 mode11+背景6时替换，MGE mode2 仍用 stock 图且保持5行。RE/ME/PE 的 stock 背景图与池水效果保持不变。
> 适用版本：Plants vs. Zombies 1.0.0.1051（EN）
> 设置保存在注册表 `HKCU\Software\PopCap\PlantsVsZombies`。
> 回退与稳定版：`pvz-mod-alpha2-2-0-stable`（当前 alpha2.2.0）、`pvz-mod-alpha2-1-3-6-stable`（上一稳定版 alpha2.1.3.6）、`pvz-mod-alpha2-1-3-5-stable`（alpha2.1.3.5）、`pvz-mod-alpha2-1-3-4-stable`（alpha2.1.3.4）、`pvz-mod-alpha2-1-3-3-stable`（alpha2.1.3.3）、`pvz-mod-alpha2-1-3-2-stable`（alpha2.1.3.2）、`pvz-mod-alpha2-1-3-0-stable`（alpha2.1.3.0）、`pvz-mod-alpha2-1-2-2-stable`（alpha2.1.2.2）、`pvz-mod-alpha2-1-2-1-stable`（alpha2.1.2.1）、`pvz-mod-alpha2-1-2-0-stable`（alpha2.1.2.0）、`pvz-mod-alpha2-1-1-stable`（alpha2.1.1）、`pvz-mod-alpha2-1-0-2-stable`（alpha2.1.0.2）、`pvz-mod-alpha2-1-0-1-stable`（alpha2.1.0.1）、`pvz-mod-alpha2-1-0-stable`（alpha2.1.0）、`pvz-mod-alpha2-0-0-1-stable`（alpha2.0.0.1）、`pvz-mod-alpha1-2-1-stable`、`pvz-mod-alpha1-2-0-stable`；总回退 hub 见 `pvz-mod-nativescreen-stable`。历史归档目录保留含点名称。

---

## 版本号

按作者约定：`beta1.0.0` 起为早期功能版，`alpha1.0.0` 起为“逆向内嵌”后的版本（编号顺序即下表所列，不代表 alpha 比 beta 旧）。

| 版本 | 主题 |
|---|---|
| beta1.0.0 | 鼠标灵敏度修改项 |
| beta1.1.0 | 窗口大小修改项 |
| beta1.1.1 | 窗口比例修改项 |
| beta1.1.2 | 窗口拉伸修改项 |
| alpha1.0.0 | 逆向工程：设置子菜单嵌入游戏本体（原生控件） |
| alpha1.1.0 | 添加 ME |
| alpha1.1.1 | 添加 MGE |
| alpha1.2.0 | seq 上限提升到 73 + 添加 AQE（Survival: Aqua (Endless)） |
| alpha1.2.1 | 添加 TEC PAUSE（勾选式高级暂停 / 0.25 倍速，全部内嵌） |
| alpha2.0.0.1 | 5077 Endless 原生 Screen 管理器（ShowTextA/B 管线、Create 单页滚动、33 僵尸网格、列表页、按钮反馈、输入/关闭） |
| alpha2.1.0 | 原版资源 + 单 `main_el.pak`、D6E/N6E 六行背景、管理器模态生命周期；exe 仅 12 字节 `main.pak`→`main_el.pak` 文件名补丁 |
| alpha2.1.0.1 | Advanced 与 Limbo Page 全部入口统一为 PE 解锁条件；所有锁定入口显示原生挂锁效果 |
| alpha2.1.0.2 | Limbo Page 的 Zen Garden 格改为 Squirrel 入口；入口与游戏内标题均为 Squirrel |
| alpha2.1.1 | AQE/MGE 重绘 1400×600 水族馆/蘑菇园背景；AQE 6 路水池行修复（第 3/4 路）；MGE 5 路核对 |
| alpha2.1.2.0 | 温室 1400×600 标准呈现；Advanced 移到 col4；新增 ZGE（Survival: Zen Garden (Endless)，seq75，page0 row2 col3）；挑战表扩到 75；锁定/解锁验证；长标题分行修复 |
| alpha2.1.2.1 | SURVIVAL 页蓝/红框新增 D6E/N6E 直接入口（seq76/77）；锁定同 ZGE；挑战表扩到 77；沿用 D6E/N6E 六行背景与出怪逻辑 |
| alpha2.1.2.2 | SURVIVAL 页 5×4 紧凑网格；模式入口互迁（page0 第 3/4 行；D6E/N6E 迁 Limbo）；page0 奖杯计数恢复 10/10；长标题分行三档 |
| alpha2.1.3.0 | R6E 六行屋顶无尽（Limbo Page）；RE 隔离与第六行清理；R6E 背景/六行几何；Starfruit/Cattail 弹道行带；小推车绘制上移 8 px |
| alpha2.1.3.2 | M6E 夜晚屋顶六行无尽（Limbo Page 第4行第2列，record78/seq79）；base15+背景5沿用 ME 夜晚/出怪；R6E 六行几何与小推车绘制按 mode8 扩展；新 M6E 夜景背景；ME 路径保持不变 |
| alpha2.1.3.3 | 5077 无尽自由存档 Create 页新增 Roof-6Rows/Moon-6Rows（14 项/5 行）；管理器创建的 R6E/M6E 存档存入 userdata\endless 并在读档恢复 mode7/8；Init Grave/Fogable 保持完整网格下一行；直接 R6E/M6E 未改 |
| alpha2.1.3.4 | 洪水无尽 FLE（Limbo Page 第4行第3列、M6E 右侧；record79/seq80；PE base13 + 背景2，五水一陆；mode9；新 `FLE_background.jpg`）；Advanced Create 页新增第15项 Flood；挑战表扩到80；PE 严格隔离 |
| alpha2.1.3.5 | PRE 水陆反转无尽（Limbo Page 第4行第4列、FLE右侧；record80/seq81；PE base13+背景2，4水2陆；mode10；新 `PRE_background.png`）；Advanced Create 第16项 `Pool-Reversed`；mode10 PoolSparkly 光效移到上下水路；挑战表扩到81条。**同号增补**：MG6E 六行蘑菇园无尽（Limbo Page 第4行第5列、PRE右侧；record81/seq82；MGE base12+背景6；mode11；新 `MG6E_background.jpg`）；第17项 `Mush Garden-6Rows`；挑战表扩到82条并迁移 ArtChallenge 种子数组；小推车绘制上移8px |
| alpha2.1.3.6 | FLE mode9 水面波纹修复：将 stock PoolEffectDraw base/shading/焦散网格纵向拉伸，覆盖连续五路水域（y=108..513）；保留 PoolSparkly 星光与 row5 草地；PE/PRE 不变；pack 不变 |
| alpha2.2.0 | 冒险模式 6-x：Adventure 原生 Almanac 风格双选页；金向日葵解锁；16 场地每关重新随机；40 波/4 旗；每关重新抽取 3 张 Dave 卡；独立 6-x 存档；AQE 出怪/舞王行修复；FE 浓雾修复；移除 New Run/Continue 选择；只替换 bass.dll |

> 注：本版版本号为 `alpha2.2.0`；上一稳定版为 `alpha2.1.3.6`（FLE 水面波纹修复）；本版包含新的冒险模式 6-x；`alpha2.1.3.1` 没有发布版。

---

## 更新日志

### alpha2.2.0 — 冒险模式 6-x、AQE/FE 修复与每关随机

**做了什么**
- **冒险子菜单**：主菜单 Adventure 改为打开原生 Suburban Almanac 双选页，标题 `Select your adventure`，左 `Amateur` 走原版普通冒险/普通 n 周目，右 `Advanced` 进入 6-x，Close X 返回主菜单。沿用原生 AlmanacDialog 的绘制与输入，仅用游戏字符串表替换标题和按钮。`Advanced` 需要 Gold Sunflower（`EarnedGoldTrophy()`），未满足时显示原生 LawnMessageBox 并拒绝启动。
- **6-x 关卡**：从 6-1 起无限递增。每关从 DE、NE、PE、FE、RE、ME、AQE、MGE、ZGE、D6E、N6E、R6E、M6E、FLE、PRE、MG6E 共 16 个场地随机抽取一个；过关时用 `Adv6xRand() % 16` 重新抽取（不排除上一关，允许连续重复），当前关地图写入独立进度用于中途续关。
- **波次与出怪**：每关 40 波，旗波在 10/20/30/40；GameMode 始终保持 Adventure，密度/进度沿用冒险，出怪类型范围按对应场地无尽模式。6-x AQE 允许池改为 DE 同款 18 类（移除 Snorkel/Dolphin），AQE 舞王仅 2、5 路合法；现有 AQE 的舞王行判定也一并修正；6-x FE 的 `LeftFogColumn()` 在 51+ 关返回 5，恢复正常浓雾。生存无尽的模式级调度（如蹦极仅旗波）未复制。
- **Dave 卡与 New Run**：每关的选卡界面重新调用原版 n 周目 `CrazyDavePickSeeds`，3 张 Dave 卡每关重抽，不再跨关固定；6-1 的 Dave 原版对话仍只在 6-1。New Run/Continue 选择页已删除：Advanced 有进度直接续当前关、无进度直接开始 6-1；重置进度需删除该用户 `userdata\adv6x` 的进度文件。
- **独立存档**：`userdata\adv6x\user<uid>_6x.dat`（36 字节：magic `LVZ6XM1`、版本 1、userId、mapId、level、3 张 Dave 卡）与 `userdata\adv6x\game<uid>_6x.dat`（当前棋盘）。6-x 激活期间挂起普通 profile 的 SaveDetails 并保存/恢复普通 level 与 moon mode，退出后墓碑与普通存档不变。
- **版本/资源**：本版只替换 `bass.dll`（`8F37B112…`，1,819,032 字节）；`main_el.pak` 与 exe 未改，因此从 alpha2.1.3.6 升级只换 DLL。

**验证**
- 16 个场地全部在 6-1 进场检查（允许池与整关实际出现种类：DE 18/19、NE 17/18、PE 20/21、FE 20/21、RE 16/17、ME 16/17、AQE 18/19、MGE 18/19、ZGE 18/19、D6E 18/19、N6E 17/18、R6E 16/17、M6E 16/17、FLE 20/21、PRE 20/21、MG6E 18/19；每场 40 波、至少 10 类）。
- 直接调用原版行合法性函数：6-x AQE 舞王合法行 2、5；现有 AQE 也由 hook 修正为 2、5。AQE 6-x 内存允许表 Snorkel=0、Dolphin=0、pool=18。旗波实测 10/20/30/40。
- 金向日葵未满足的新 user profile 在 Advanced 显示 `Gold Sunflower Required` 且不启动；满足者可直接进入 6-x。
- 用原版 `mLevelComplete=1` 触发真实过关切换：6-1 → 6-2 走 `PreNewGame`，场地与 3 张 Dave 卡均重抽；DE 6-1 的卡片 `28,22,35` → 6-2 MG6E 的卡片 `6,28,31`，meta 更新为 level 52。FE 关卡内浓雾可见。普通 Amateur 路径（新用户与有通关记录的 user2）均不触发 6-x。
- 本版功能验证在版本串仍为 alpha2.1.3.6 的最终功能构建上完成；最终 alpha2.2.0 只改版本串后重编译并完成启动/子菜单烟测。没有逐一自然打完 16 个场地的 40 波；过关推进用原版过关标志触发。测试后恢复用户数据，当前用户 6-x 存档保留。

**证据**
- `HANDOFF-ALPHA2.2.0.md`、`verification-alpha2.2.0*`、`adv6x-alpha2.2.0.diff`、`version-alpha2.2.0.diff`、`verification/adv6x_all_fields.png`。

### alpha2.1.3.6 — FLE 水面波纹修复

**做了什么**
- **问题与根因**：FLE 的水面只有底图上的静态水和 `PoolSparkly` 星光。`FlePoolEffectDrawDetour` 在 `g_moonMode == 9` 时直接返回，完全跳过了 stock `PoolEffectDraw`（0x469DE0）的 base/shading/焦散水面网格。
- **实现**：只对 mode9 增加 `FlePoolEffectDrawStretched()`。stock 水面网格原本按 15×5、`IMAGE_POOL` 高度159（y=279..438）绘制；绘制时临时将 `IMAGE_POOL` 高度元数据 159→405、焦散 y 常量（30/288）按 405/159 缩放为 76.415/301.925、Graphics clip 高度 600→700、`mTransY` 偏移 -171，使网格覆盖 FLE 底图的 y=108..513 连续水域；调用后立即恢复全部临时值。若运行时常量校验失败，则回退到三份纵向平移副本。
- **边界与资源**：只有 mode9 生效；row5 草地不变；PE mode0 / PRE mode10 的 stock 图像、行型、水面偏移与 PoolSparkly 搬移均保持；`main_el.pak` 与 exe 均不改。
- **验证**：管理器测试档 `FLErip.dat`（`FLEui.dat` 的副本）同存档前后两帧（约0.9秒）；左上无星光水域的像素变化率 0.72%→79.84%，平均绝对差 0.074→7.277。播放后运行时确认 `IMAGE_POOL` 高度和焦散常量恢复为159/30/288；PRE 存档副本复测正常，PRE 上下水道仍正常显示。FLE 修复的功能验证在版本串仍为 alpha2.1.3.5 的 work2 工作构建上完成；最终 alpha2.1.3.6 只把版本串改为 alpha2.1.3.6 后重编译并做启动/安装烟测。证据见 `HANDOFF-ALPHA2.1.3.6.md`、`verification-alpha2.1.3.6*`。
- **构建与资源**：`bass.dll` 仅把版本串改为 alpha2.1.3.6 后重编译；`main_el.pak` 沿用 alpha2.1.3.5（`95E211BD…`，2,420 条目）；exe 补丁不变。新稳定技能 `pvz-mod-alpha2-1-3-6-stable`，上一稳定版 `pvz-mod-alpha2-1-3-5-stable`。
- **尝试过但弃用**：先尝试把 stock 水面网格分三份纵向平移覆盖；水面内部会出现横向纹理接缝，因此最终采用单网格纵向拉伸。

### alpha2.1.3.5 同号增补 — MG6E（Mush Garden-6Rows (Endless)）与小推车绘制上移

**做了什么**
- **直接 MG6E**：`Limbo Page`（page2）第4行第5列、PRE正右侧新增 `Mush Garden-6Rows (Endless)`；挑战记录 **index 81 / seq 82 / mode 11**，卡面沿用该页 frame 10。游戏内与管理器底部标题均为精确 `Mush Garden-6Rows (Endless)`；直接卡面为 `Mush Garden-` / `6Rows (Endless)`（连字符后两个换行空格只用于适配牌匾）。
- **解锁/存档**：`MapUnlockIndex(81) -> PE record12`，与 PRE 一样需要 PE 10/10；user4 临时9/10时全锁且点击无效、恢复10/10后可启动（user1也可启动）。`ModeNote(seq82)` 返回 MGE base **12**，`g_moonMode=11`，`FixBgForMode=background6`；`FixSaveSeq`/`FixFlagsSeq` 把 mode11+seq12或13映射到 **82**，直接存档 `game<user>_82.dat`、旗帜索引81。
- **挑战表与数组**：由81条扩到 **82条**（record81位置 `0x6A3338`、表尾 `0x6A3350`、构造循环尾 `0x6A3358`、计数 `0x52`、`ButtonPress`/flags 上界 `0x51`、`MapUnlockIndex` 70..81）。原 `gArtChallengeSunFlower[6][9]` 起始处被 record81 占用前24字节，已把216字节数组复制到堆并重定向3个引用（`0x424A1C`/`0x424CFF`/`0x424E57`）；Art Challenge Sunflower 重新进入到 `appmode=40` 验证通过。
- **规则与场地**：MG6E 沿用 MGE base12+background6 的出怪/昼夜；初始允许僵尸种类实测与 MGE 一致为 `[0,2,4,19]`。六行 `rows={1,1,1,1,1,1}`，6个割草机，第6行种植实测；`PixelToGridY`/`GridToPixelY` 在 mode11+bg6 打开六行分支，不改变 MGE 的五行。
- **底图**：用户提供的1400×600 JPEG作为 `IMAGE_MG6E_BACKGROUND`（`images\MG6E_background.jpg`，117,994字节）成为第7个 extra image；只在 mode11+background6 选择。MGE mode2 仍使用 stock 蓝/橙图。
- **小推车**：`R6eLawnMowerDrawVisual()` 新增 mode11/background6 分支，在绘制副本上 `mPosY -= 8.0f`（与 R6E/M6E 同口径）；live mower、行号、攻击框与触发逻辑不变。用同一测试存档前后对照，6排红色帽顶屏幕y从263/416/569/722/875/1028变为248/401/554/707/860/1013，全部上移15屏幕像素（1.8×缩放取整；代码为8 game px）。
- **Advanced Create**：背景由16项扩到 **17项**（3列6行），第6行第1列 `Pool-Reversed`，第6行第2列 `Mush Garden-6Rows`；`kSbBgKeys[17]`/`g_sbBgSel[17]`/`SbGridCount(0)=17` 及相关循环同步；Init Grave/Fogable 仍由网格高度自动排在下一行；滚动上限700。raw16→mode11+background6，创建日志 `manager create MG6E rawbg=16 -> boardbg=6 mode=11`，存档写 `userdata\endless`；读档按 bg6+六行全NORMAL恢复，日志 `detected MG6E save (bg=6 rows=1,1,1,1,1,1), mode=0 -> 11`；管理器 MG6E 标题为专属完整标题。普通 background6/MGE row5为DIRT，不会误判。
- **资源与隔离**：`main_el.pak` 更新为 **28,763,337字节 / 2,420条目**（SHA256见顶部），新增 `images\MG6E_background.jpg`；PRE/FLE/R6E/M6E资源保留。同号更新也必须同时替换 DLL 与 pack；仅用初始 PRE-only 的2,419条目 pack或旧DLL会缺少 MG6E。MGE stock背景/5行、N6E、M6E、PRE、Art Challenge Sunflower 回归通过；小推车只改绘制条件。

**验证与冻结**
- 功能验证（work2）覆盖 MG6E 直接启动、标题/背景/六行/第6行种植、`game1_82.dat` 保存与Continue、user4 9/10锁测、Create第17项/选中/创建、管理器读取/检测、与已有所得存档/模式的隔离；小推车（work3）使用同一 `MG6Emower.dat` 存档在 work2/work3 下完成前后对照。
- 用户现有 `MG6Eui.dat`/`game1_82.dat` 在小推车修改前已由用户正常游玩更新，本次小推车测试未加载/覆盖；测试期间新增/保留 `MG6Emower.dat`。旧 direct 存档、用户档案与旧 endless 存档哈希未被 MG6E 测试互写。
- 未单独执行完整打一旗后的 MG6E flags index81 写入测试；PRE 初始冻结的81条/16项/2,419条目记录保留在下方历史条目。
- 同号更新前 PRE-only alpha2.1.3.5 的稳定技能/zip/备份保存在 `backup\pre-mg6e-freeze-alpha2.1.3.5-20261220-185033\` 等目录，不自动恢复。

### alpha2.1.3.5 — PRE（水陆反转无尽）、Advanced Pool-Reversed 与光效搬移

> 此条记录 alpha2.1.3.5 初始冻结（当时只含 PRE）的状态，保留作历史；同号 MG6E 增补已将挑战表扩到82条、Create扩到17项、pack更新到2,420条目。以下“未实现 MG6E”“81条”“16项”“2,419条目”等为当时记录，不是当前值。

**做了什么**
- **PRE 直接入口**：
  - `Limbo Page`（page 2）第4行第4列、FLE正右侧新增 `Survival: Pool-Reversed (Endless)`；挑战记录 **index 80 / seq 81 / mode 10**，卡面沿用该页 frame 10。游戏内/加载标题为完整 `Survival: Pool-Reversed (Endless)`。
  - 卡面标签受 stock 两行、约107px牌匾宽度限制，使用短标签 `Pool-Reversed` / `(Endless)`；此前试验过运行时复制/缩放 stock 字体，会触发 `nvd3dum.dll` 崩溃，最终构建不含该代码。
  - 挑战表从80条扩到81条：表尾 `0x6A3320`、构造循环尾 `0x6A3328`、相关循环计数到 `0x51`；`ButtonPress` ID 上界、flags 标签范围到 `0x50`；`challengeCompleted` 对 seq81 返回 false。`MapUnlockIndex` 把 record80 映射到 PE record12，解锁/挂锁规则与 FLE/PE 相同。
  - `ModeNote(seq81)` 设置 `g_moonMode=10`，返回 PE base **13**；`FixSaveSeq`/`FixFlagsSeq` 在 mode10 + seq13 时写入 **81**，直接存档 `game<user>_81.dat`、旗帜索引80。PE 的 record12/seq13/`game1_13.dat` 不受影响。
  - 受控验证：user4 9/10 时 Limbo 全部挂锁、点击 PRE 无新日志/无棋盘、无 `game4_81.dat`；恢复10/10后可解锁并启动；user1 10/10 可启动 PRE。直接存档/Continue 已验证，`game1_81.dat` 退出写出并在 mode10 恢复。
- **场地、底图与水面/光效**：
  - PRE 复用 PE 的 base seq13 + 原 Pool 背景2，继承 PE 的出怪和昼夜判定。mode10 下 rows `{2,2,1,1,2,2}`（0-based rows 0,1,4,5 水路；rows 2,3 陆路）；4个泳池清洁车 + 2个普通割草机。
  - 用户提供的1400×600 PNG作为 `IMAGE_PRE_BACKGROUND`（`images\PRE_background.png`）成为第6个 extra image；`Board::DrawBackdrop` 的背景2分支仅在 mode10 选择它。PE/FLE 的 stock 图像与行型保持。
  - 原版 `PoolEffectDraw`（0x469DE0，调用点0x416585）在 mode10 被调用两次，通过 Graphics `mTransY` 偏移 **-163**（上方水池）和 **+160**（下方水池）；PE mode0 仍单次 stock 调用，FLE mode9 仍跳过 stock 池水覆盖。
  - PoolSparkly 闪光粒子：stock PE 在 `(450,295)` 创建单套系统，范围覆盖中间两路。mode10 在 Board::Update 的 `0x416000` AddTodParticle 调用点改为创建两套：`(450,132)` 与 `(450,455)`（与水面偏移一致），把上方系统返回给 stock 调用者；其他模式仍走原调用。中间陆路的移动光点被移除，PRE 底图烘焙的静态白色花点保留（不是粒子效果）。
  - 受控验证：在正常游玩两帧（约650ms）中，中间无遮挡草地区域的帧差为0，水域仍在动；种子选择器/棋盘可见上下两片水池的闪光，中间没有移动颗粒。
- **Advanced Create 页**：
  - 5077 `ENDLESS` Create 页背景由15项扩为 **16项**（3列6行），在 `Flood` 之后第6行第1列新增 `Pool-Reversed`（`[ELSELECT_GROUND7]`）；`Flood`（FLE）第15项保留。`kSbBgKeys[16]`、`g_sbBgSel[16]`、`SbGridCount(0)=16`、`SbBgSelected`/`SbSelectedBackground`/点击互斥循环同步到16。
  - 背景网格仍由数据表自动推进；`Init Grave`/`Fogable` 继续自动排在完整16项（6行）网格下一行，没有写死 y 坐标。Create 页滚动上限仍为700，滚到底仍可点到 Create。
  - 管理器 raw background **15** → `g_moonMode=10` + `g_esBgChoice=2`；创建日志 `manager create PRE rawbg=15 -> boardbg=2 mode=10`，标题 `Survival: Pool-Reversed (Endless)`；管理器自由存档仍写 `userdata\endless\<name>.dat`。
  - 读档时 `EsFreeSixRowModeFromBoard()` 以 `bg=2` + rows `{2,2,1,1,2,2}` 恢复 mode10；FLE `{2,2,2,2,2,1}`→mode9、普通 Pool `{1,1,2,2,1,1}`→0保持。日志 `detected PRE save (bg=2 row0=2 row2=1 row5=2), mode=0 -> 10`。
  - 受控测试存档 `userdata\endless\PREUI.dat`：Create 后退出时写出，读档/退出后再次写出；管理器 Load 后恢复 PRE 棋盘与标题。FLE 直接/管理器路径、R6E/M6E 自由存档路径及 `g_esLoadProbe`/模态生命周期均保持。
- **资源与隔离**：
  - `main_el.pak` 更新为 **28,645,248 字节 / 2,419条目**（SHA256见上），新增 `images\PRE_background.png`（用户提供，1,194,249字节，1400×600）；FLE/M6E/R6E 等资源保留。使用本版 `pack_main_el.py`+`pak-inputs` 可复现该 SHA256。
  - **alpha2.1.3.4 → alpha2.1.3.5 必须同时替换 `bass.dll` 与 `main_el.pak`**；只换 DLL 会缺 PRE 图片。exe 的12字节文件名补丁不变。
  - PRE 与 PE/FLE 隔离：PE mode0 的图像/行型/池水覆盖保持；FLE mode9 的底图/五水一陆/池水跳过保持；PRE record80/seq81/`game1_81.dat`、FLE record79/seq80/`game1_80.dat`、PE `game1_13.dat` 不互写。受控测试中 `user1.dat`、`user4.dat`、`game1_13.dat`、`game1_78.dat`、`game1_80.dat` 哈希未变。
  - 挑战表当前止于 record80（81条），PRE 记录位于 `0x6A3320`，紧邻 `0x6A3338` 的第二张 ArtChallenge 数组；**实现 MG6E 等新模式前必须搬迁/重规划该数组与所有边界**。
  - 未实现 MG6E；完整打一旗后的 flags index80 写入测试未单独执行（直接存档/Continue 与管理器创建/读取已验证）。
- **验证与冻结构建**：
  - 功能/入口/管理器/隔离验证主要在版本串仍为 alpha2.1.3.4 的 work9/work10 功能工作构建上完成（PRE 棋盘、光效两帧、管理器 PREUI 创建/读档、user4锁测、PE/FLE隔离）。最终 alpha2.1.3.5 只把 `LEAFVZ_VERSION` 改为 `alpha2.1.3.5` 后重编译。
  - 最终 alpha2.1.3.5 安装后于 2026-12-20 16:25:34 启动，日志 `LeafVZ alpha2.1.3.5 worker start`；16:25:57 打开管理器（7 saves）；进入 Create 页确认16项背景含 `Pool-Reversed` 并选中。游戏保持运行在 Create 页，PvZ Tools 未关闭。
  - 冻结构建：`bass.dll` `9BC06062B14C54CEF028A7C9CD267C57CCA41AFDB1A2861CDBF00035688C9582`（1,798,566字节）；`pvzopt.cpp` `4FE0913319EDE5ABC8C6A2A39ADF54948F864F569B2490C538F9B712F71D5827`（383,177字节）；`embedded\sbstrings.h` `2A35DAAB672F37CCAA6F8DF0A27D30176247C1A9F37F0F6C642936955F698B98`（5,383字节）；`main_el.pak` `46CB2DCE2BBC1CB70F9440D81CF59A1D6B9EF8C3998485078E544F8186312309`（28,645,248字节/2,419条目）；exe 原版 `BFB456FC…`，补丁后 `C8F7D869…`（未变）。
  - 截图/日志：`verification-alpha2.1.3.5_manager_create.png`、`verification-alpha2.1.3.5_manager_pre_selected.png`、功能构建的 PRE 棋盘/光效/管理器截图与 `verification-alpha2.1.3.5.log`。

> 历史记录：alpha2.1.3.4 当时 FLE 跳过 stock 池水覆盖层；该行为已在 alpha2.1.3.6 改为纵向拉伸覆盖（见顶部 2.1.3.6 节与最新“已知边界”）。

### alpha2.1.3.4 — 洪水无尽（FLE）与 Advanced Create 页 Flood

**做了什么**
- **FLE 直接入口**：
  - `Limbo Page`（page 2）第 4 行第 3 列、M6E 右侧新增 `Survival: Flood (Endless)`；挑战记录 **index 79 / seq 80**，卡面沿用该页 frame 10。
  - 挑战表从 79 条扩到 80 条：表尾 `0x6A3320`、构造循环尾 `0x6A3328`、四个循环计数立即数到 `0x50`；`ButtonPress` ID 上界和 flags 标签范围到 `0x4F`；`challengeCompleted` 对 seq80 返回 false。
  - `MapUnlockIndex` 把 record79 映射到 PE record12，解锁/挂锁规则同 M6E；10/10 解锁、9/10 挂锁和点击无效已用 user4 验证。
  - `ModeNote(seq80)` 设置 `g_moonMode=9`，返回 PE base **13**；`FixSaveSeq`/`FixFlagsSeq` 在 mode9 + seq13 时写入 **80**，直接存档 `game<user>_80.dat`、旗帜索引 79。PE 的 record12/seq13/`game1_13.dat` 不受影响。
- **场地与底图**：
  - FLE 复用 PE 的 base seq13 + 原 Pool 背景 ID 2，因此出怪表与白天/黑夜判定沿用 PE。
  - mode9 下将行型覆盖为 rows 0–4 水路（2）、row5 草地（1），日志为 `bg=2 mode=9 appmode=13 rows=2,2,2,2,2,1`。
  - 用户提供的 1400×600 底图作为 `IMAGE_FLE_BACKGROUND`（`images\FLE_background.jpg`）成为第 5 个 extra image；`Board::DrawBackdrop` 的背景2分支仅在 mode9 选择它。原版 `PoolEffectDraw` 的固定矩形池水覆盖层也仅在 mode9 跳过，避免压住底图；PE 的池水效果保留。
- **Advanced 无尽自选存档**：
  - 5077 `ENDLESS` Create 页背景选项由 14 项扩为 **15 项**（3 列 5 行），在 `Moon-6Rows` 右侧新增 `Flood`；仍为单选。Init Grave/Fogable 继续由数据表自动排在完整背景网格下一行，没有写死 y 坐标。
  - 管理器 raw background **14** → `g_moonMode=9` + `g_esBgChoice=2`（stock Pool）；创建日志 `manager create FLE rawbg=14 -> boardbg=2 mode=9`。管理器自由存档仍由 `g_esFreeOn` 写入 `userdata\endless\<name>.dat`。
  - 读档时 `EsFreeSixRowModeFromBoard()` 以 `bg=2` + rows `{2,2,2,2,2,1}` 恢复 mode9；普通 Pool 的 `{1,1,2,2,1,1}` 不会误判。
  - 管理器 FLE 自由存档的底部标题为 `Survival: Flood (Endless)`；R6E/M6E 管理器自由存档仍为通用 `Survival: Endless`。
- **资源与隔离**：
  - `main_el.pak` 更新为 27,450,907 字节 / 2,418 条目，新增 `images\FLE_background.jpg`；exe 文件名补丁不变。alpha2.1.3.3 → alpha2.1.3.4 必须同时替换 `bass.dll` 与 `main_el.pak`。
  - PE 的 mode0、Pool 图像、stock 行型 `{1,1,2,2,1,1}`、池水覆盖层和 `game1_13.dat` 均保持；FLE 的 mode9 钩子与 PE 隔离。直接 FLE 在 `game1_13.dat` 存在时不会读取 PE 存档。
  - alpha2.1.3.4 只把功能工作构建的版本串从 `alpha2.1.3.3` 改为 `alpha2.1.3.4` 后重编译；功能测试在版本串仍为 `alpha2.1.3.3` 的 FLE 工作构建上完成。
- **验证**：
  - 直接 FLE：日志 `ModeNote seq=80`、`mode: FLE start`、`rows=2,2,2,2,2,1`；退出生成 `game1_80.dat`；再次点击 FLE 卡出现 FLE 自己的 Continue 并可从 mode9 恢复。
  - 管理器：Create 日志 `manager create FLE rawbg=14 -> boardbg=2 mode=9`；测试存档 `FLEui.dat` 在 `userdata\endless` 落盘；读档日志 `detected FLE save (bg=2 row0=2 row5=1), mode=0 -> 9`。
  - 入口锁（user4）：10/10 点击日志 `ModeNote seq=80`；9/10 时 Limbo Page 全部挂锁，点击 FLE 无新日志、无新 Board、无 `game4_80.dat`，测试后恢复 user4 10/10 与 `CurUser=111`。
  - 隔离：`game1_13.dat` `/game1_78.dat` / user1.dat 哈希未变；PE board 日志仍为 `bg=2 mode=0 rows=1,1,2,2,1,1`。测试新增并保留 `game1_80.dat` 与 `FLEui.dat`，不自动恢复或覆盖其他玩家存档。
  - 最终 alpha2.1.3.4 安装后启动确认 `LeafVZ alpha2.1.3.4 worker start`、FLE 三个钩子、limit80、5 个 extra image；打开管理器（6 saves）并进入 Create 页确认 `Flood` 选项。
- **冻结构建**：
  - `bass.dll` SHA256 `B9EB9623F5E7DDE77350B4DC8F64901138D451F166BF619F9675986F3A9F71A1`（1,797,551 字节）。
  - `pvzopt.cpp` SHA256 `2A9D33ADEE6A94BC5E70B47335A87E4A0158B56C256765499FEB2CC21D4E873B`（371,979 字节）。
  - `embedded\sbstrings.h` SHA256 `73E82874F7D44A472069BEDF56A0F95D614BCC6AD2F31452C5CDBB3AE7819AFA`（5,313 字节）。
  - `main_el.pak` SHA256 `8388F435FA816883ADCC95418AC5AF9804EF5F1FBB99044CA9524CA5D0D3415A`（27,450,907 字节，2,418 条目）。
  - `images\FLE_background.jpg` SHA256 `3AEBE093D49266A55EC46C1E50767A515F5E0BC57831004ADD24508E4EBEA7A7`（101,741 字节，1400×600）。
  - exe：原版 `BFB456FC…`，补丁后 `C8F7D869…`（未变）。

### alpha2.1.3.3 — 5077 无尽自由存档 Create 页：Roof-6Rows / Moon-6Rows

**做了什么**
- **Create 页与布局**：
  - 5077 `ENDLESS` 管理器的 Create 页背景选项由 12 项扩为 14 项（3 列 5 行），在 `Night-6Rows` 之后增加 `Roof-6Rows`、`Moon-6Rows` 两个勾选项；仍为单选。
  - Init Grave / Fogable 的显隐规则未改（Night/Night-6Rows、Fog），其位置仍由 5077 数据表的 `GRID → CHECK...` 顺序和网格高度自动推进，始终排在完整 14 项背景网格的下一行，不再与新选项冲突。没有为新选项写死扩展行坐标。
  - Create 页滚动上限仍为 700；新增一行后滚到底仍可点到 Create。
- **管理器 R6E/M6E 存档**：
  - Create 页原始选择 12/13 在 `EsStartChallengeNow()` 中映射为：12 → `g_moonMode=7` + stock 背景 4；13 → `g_moonMode=8` + stock 背景 5。管理器仍以原 5077 base seq13 启动，不新增挑战记录/表项。
  - 管理器存档继续由 `g_esFreeOn` 走 `userdata\endless\<name>.dat`；直接 R6E/M6E 的 `game<user>_78.dat` / `game<user>_79.dat` 路径、record/seq、base15、标题和图像逻辑均未改。
  - 读取管理器存档时，`EsFreeSixRowModeFromBoard()` 按 stock 背景 4/5 + 第 6 行 NORMAL 恢复 mode7/mode8；普通 Roof/MoonNight 使用 4/5 但 row5 为 DIRT，D6E/N6E 使用背景 10/11，不会误判。
  - `g_esLoadProbe` 在读档期间抑制 stock-RE 第六行清理（`RoofRowsNeedFix`/`RoofRowFixOnGameThread`），检测完成后清零，避免 R6E 读档的 row5 NORMAL 在 mode 恢复前被清掉。
- **资源与范围**：
  - 不修改 `main_el.pak`（仍为 alpha2.1.3.2 的 27,349,074 字节 / 2417 条目 / SHA256 `2BFC0D76A05CBE311ECEF9964DADA4B846D5DF98C02E18C4EFD0835DBB84EB0C`）和 exe 文件名补丁；没有新增背景图片或挑战记录。
  - 直接 Limbo R6E/M6E 与 ME 的全部现有行为保持；管理器 R6E/M6E 是 5077 自由存档变体，游戏内底部标题仍为通用 `Survival: Endless`，不是直接模式的专属标题。
- **验证**：
  - UI：最终构建 Create 页截图确认第 5 行两个新选项；Night / Fog / Night-6Rows 的 Init Grave / Fogable 均位于完整网格下一行；Roof-6Rows / Moon-6Rows 不显示扩展行。截图见 `release-alpha2.1.3.3` 与稳定技能 `refs\verification-alpha2.1.3.3_*`。
  - 功能：管理器创建日志出现 `manager create R6E rawbg=12 -> boardbg=4 mode=7` 与 `manager create M6E rawbg=13 -> boardbg=5 mode=8`，棋盘为 `bg=4 mode=7` / `bg=5 mode=8` 且 `rows=1,1,1,1,1,1`；测试生成的 `userdata\endless\56.dat`（R6E）与 `M6eui.dat`（M6E）保留。读档日志 `detected R6E save (bg=4 row5=1), mode=0 -> 7` 与 `detected M6E save (bg=5 row5=1), mode=0 -> 8`，加载后显示对应六行屋顶。
  - 直接隔离：直接 `game1_78.dat` / `game1_79.dat` 测试前后哈希保持 `C600ADBD...` / `51438D06...`，没有管理器存档写入 direct 路径；本次无新增挑战入口，无需重复 user4 入口锁测。
  - 冻结：`LEAFVZ_VERSION` 改为 `alpha2.1.3.3` 后重新编译；2026-12-20 11:03:13 安装启动，日志出现 `LeafVZ alpha2.1.3.3 worker start` 及原有 limit79/R6E hooks；随后进入管理器 Create 页完成截图烟测。冻结前快照 `backup\pre-alpha2.1.3.3-20261220-110255` 仅作备份，不自动恢复或覆盖玩家存档。
- **冻结构建**：
  - `bass.dll` SHA256 `2FB3A8CE09F4ABC3FA90777C9CA9477159143FA95E448478EA7EB85ECF633641`（1,793,999 字节）。
  - `pvzopt.cpp` SHA256 `BE54CA402C78800B75974C4C5BB71FBB5B1B8B608B5C5D4440248DDF2DB2BDF7`（362,189 字节）。
  - `main_el.pak` SHA256 `2BFC0D76A05CBE311ECEF9964DADA4B846D5DF98C02E18C4EFD0835DBB84EB0C`（27,349,074 字节，2417 条目，未变）。
  - exe 文件名补丁未变；原版 `BFB456FC…`，补丁后 `C8F7D869…`。
  - 功能验证在 `LEAFVZ_VERSION` 仍为 `alpha2.1.3.2` 的工作构建上完成；alpha2.1.3.3 只改版本串并重编译，随后完成启动与管理器 Create 烟测。

### alpha2.1.3.2 — M6E 夜晚屋顶六行无尽

**做了什么**
- **入口与模式**：
  - 在 `Limbo Page`（page 2）第 4 行第 2 列（row3 col1，R6E 正右方）新增 M6E；卡面 `Survival: Moon-` / `6Rows (Endless)`（连字符后仅换行空格），游戏内标题 `Survival: Moon-6Rows (Endless)`。这是 **record 78 / seq 79**，卡面使用 frame 10（花瓶缩略图）。
  - 挑战表 78 → 79 条：4 个循环计数立即数 `0x4E→0x4F`，记录表尾 `0x6A3308`、构造循环尾 `0x6A3310`、可见性循环 14 组到 `0x6A33A0`；按钮数组扩到 96 槽并初始化 73..95 为哑元；`ButtonPress` id 上限 `0x4E`，flags 标签范围 `0x4E`。`MapUnlockIndex` 把 record 78 映射到 record 12（PE 10/10，同 Advanced），`challengeCompleted` 对 seq 79 返回 false。
  - 新 `g_moonMode=8`；`ModeNote(seq 79)` 设为 base15（`SURVIVAL_ROOF_ENDLESS`）；`FixFlagsSeq`/`FixSaveSeq` 在 mode8+base15 时写 79；`FixBgForMode` 返回背景 **5**；`ApplyModeTitles` 只在 mode8 使用 M6E 标题。存档/旗帜映射为 seq79（`game<user>_79.dat`，flags 索引 78）。
  - M6E 的白天/夜晚判定和出怪逻辑使用 ME 同源的 **base seq15 + 背景5**（Roof Endless 波次与夜晚规则）；没有新建波次表，也没有占用/改写 ME 的 mode1 或 record70。
  - **ME 严格隔离**：ME 的 record70、seq71、mode1、标题、存档/旗帜映射、背景5 stock 路径均未修改；M6E 的六行、背景、标题、存档、解锁等所有新行为由 mode8 或 record78 门控。为遵守“严禁修改任何和 ME 相关的东西”，本版没有增加会改变背景5/ME 行为的残留第六行清理；如果把 M6E 已保存的 Board 用 PvZ Tools 原地切换显示为 ME，row5 可能仍保留 M6E 内容（现有 R6E 背景4清理不处理背景5）。
- **六行共享与背景**：
  - R6E 的六行逻辑现在接受 **(mode7+背景4)** 或 **(mode8+背景5)**：row5 slot 设为 NORMAL（`0x40A6BC`）；`GridToPixelY`/`PixelToGridY` 共用 R6E 的 9×6 网格表（71 px 行距、80 px 列距、每列 eaves 顶、`g_r6eEaveTops={534,514,498,480,460,444,442,441,442}`、植物锚点 `cellTop-31`）；其它模式（包括 ME mode1+背景5）仍走原 stock 分支。鼠标/种植用可视 cell 行带；Starfruit/Cattail 通过返回地址选择的弹射物行带不变。
  - 小推车绘制桥也接受 **mode8+背景5**，只对临时副本上移 `mPosY` 8 px；真实 `mPosY`、`mRow`、50×80 攻击矩形和触发/判行逻辑未改。ME mode1 仍用原绘制。
  - 新 `main_el.pak`（27,349,074 字节，2417 条目，SHA256 `2BFC0D76A05CBE311ECEF9964DADA4B846D5DF98C02E18C4EFD0835DBB84EB0C`）加入 `IMAGE_M6E_BACKGROUND` 与 `images\M6E_background.jpg`（1400×600 JPEG，105,521 字节，SHA256 `3511B62F6037D4CD86659C6249E3DEDC19E3BE2F6F09C9BD21BA322F394EB7F8`），作为第 4 个 extra image 载入。
  - `Board::DrawBackdrop()` 的背景5分支在 mode8 选择 M6E 图像；其他模式（包括 ME mode1）继续使用 stock `IMAGE_BACKGROUND6BOSS`。R6E 背景、5077 背景、1400×600 Aquarium/Mushroom Garden/温室输入继续保留；旧 `main_el.pak`（`C18BF144…`）没有 M6E 资源，不能与 M6E 版 DLL 混用。
- **验证**：
  - 用户已确认其他正确性（标题/卡片、六行场地、夜晚/出怪、R6E/M6E/ME 隔离等）；本版新增的入口锁止/解锁由本次在 **user4** 独立验证：10/10 时 M6E 卡片无挂锁，点击后日志出现 `mode: ModeNote seq=79` / `mode: M6E start`，进入新游戏选卡，未生成 `game4_79.dat`；9/10 时把 `user4.dat` 的 record0 从 5 改为 4，重启后 Limbo Page 全部卡片（含 M6E）显示原生挂锁/`?`、标题隐藏，点击 M6E 没有新 `ModeNote`/新 Board/新日志，截图保持不变；`user4.dat` 测试后恢复为原 10/10 哈希，`CurUser` 按正确字符串类型恢复为 `111`，user1 未被 lock 测试改写，PvZ Tools 未关闭。证据见 `verification-alpha2.1.3.2.log` 与配套截图。
  - 本次冻结把 `LEAFVZ_VERSION` 从 M6E 功能验收时的 `alpha2.1.3.0` 改为 `alpha2.1.3.2` 并重新编译；2026-12-20 10:04:32 安装后启动到标题页，日志确认 `LeafVZ alpha2.1.3.2 worker start`、M6E record/limit79、背景5 M6E hook、GridToPixelY/PixelToGridY 的 modes7/8、mower modes7/8 和 4 个 extra image。游戏保持标题页运行，PvZ Tools 未关闭。
  - **版本号说明**：按用户指定直接发布 `alpha2.1.3.2`，没有 `alpha2.1.3.1` 发布版。
- **冻结构建**：
  - `bass.dll` SHA256 `F59005C1C1E1DA4762FEF219EBEEECA3BA307514623ED7494BEC93CFB44756AA`（1,792,425 字节）。
  - `pvzopt.cpp` SHA256 `F02A822F6F8191482E1AEA82FFB5EED8B2AB5290C7BC44B46C4FD74E59779ECC`（358,908 字节）。
  - `main_el.pak` SHA256 `2BFC0D76A05CBE311ECEF9964DADA4B846D5DF98C02E18C4EFD0835DBB84EB0C`（27,349,074 字节，2417 条目）。
  - exe 文件名补丁未变；原版 `BFB456FC…`，补丁后 `C8F7D869…`。
  - M6E 功能验证在版本串仍为 `alpha2.1.3.0` 的功能工作构建上完成；`alpha2.1.3.2` 构建只改版本串，重编译后启动烟测通过。

### alpha2.1.3.0 — R6E 六行屋顶无尽与 RE 隔离

**做了什么**
- **入口与模式**：
  - 在 `Limbo Page`（page 2）第 4 行第 1 列（row3 col0）新增 `Survival: Roof-` / `6Rows (Endless)`；游戏内标题为 `Survival: Roof-6Rows (Endless)`。这是 **record 77 / seq 78**，卡面使用 frame 10（花瓶缩略图）。
  - 挑战表 77 → 78 条；记录表尾、构造函数末尾和循环计数同步扩展；`MapUnlockIndex` 把 record 77 映射到 record 12（PE 10/10），与 Advanced 使用同一解锁条件。`challengeCompleted` 对 seq 78 返回 false。`ButtonPress`/flags 标签范围随记录上限更新。
  - 新 `g_moonMode=7`；`ModeNote(seq 78)` 设为 base15（`SURVIVAL_ROOF_ENDLESS`）；`FixFlagsSeq`/`FixSaveSeq` 在 mode7+base15 时写 78；`FixBgForMode` 使用背景4；`ApplyModeTitles` 只在 mode7 使用 R6E 标题。存档/旗帜映射为 seq78（`game<user>_78.dat`）；R6E 不与 RE 共用 record、存档、图像或逻辑。
  - R6E 复用 Roof Endless 的 stock 波次/出怪逻辑并启用六行，没有新增波次表；没有移植 R6E v0.3 未包含的 A-TAS extras（AllowSkyAmbush、GridTypeEdits 等）。
  - 10/10 时 R6E 可进入；9/10 时 Limbo Page 全部卡片（含 R6E）显示原生挂锁/`?` 且点击无效。D6E/N6E 仍在 row2 col3/col4，Tree of Wisdom 仍被 N6E 覆盖；page0 5×4 布局不变。
- **背景与 main_el.pak**：
  - 新 `main_el.pak` SHA256 `C18BF144BC113D24F8EDC71028F384086197A5436534D5397008C808124E3F07`（27,243,461 字节，2416 条目）。
  - 新增 `IMAGE_R6E_BACKGROUND` 资源和 `images\R6E_background.png`；图像为 1400×600 PNG（1,078,009 字节，SHA256 `6C62D2E450CA34BD7F7792298C454C844418C86465FFFC228328A5B038DFD529`），作为第三个 extra image 载入。
  - `Board::DrawBackdrop()` 的背景4分支在 mode7 时选择 R6E 图像；其他模式继续使用原 `IMAGE_BACKGROUND5`；RE/ME 的背景资源未被替换。原基础资源、5077 背景、1400×600 Aquarium/Mushroom Garden/温室输入继续保留。
- **六行几何与行映射**：
  - 屋顶第6行 slot 在 mode7 + 背景4时设为 NORMAL（hook `0x40A6BC`）；`GridToPixelY` 使用固定 9×6 网格/71 px 行距/80 px 列距/每列 eaves 顶；`PixelToGridY` 使用可视 cell 行带并保留原版 y<80 guard。最终 `g_r6eEaveTops={534,514,498,480,460,444,442,441,442}`，列3/列4 分别上移 8/6 px。
  - 植物锚点为 `cellTop-31`；鼠标、种植、铲子走可视行带；Starfruit 内联直射和 Cattail 的 `PixelToGridYKeepOnBoard`/弹道行更新通过返回地址选择“实体/弹射物 lane bands”；Cob Cannon 的 KeepOnBoard 尾调用保留可视行带。二者不是互逆关系，不能改成简单互为逆函数。
  - RE 残留清理：背景4且前5行 NORMAL、但当前不是 R6E 或 row5 异常时，游戏线程把 row5 设 DIRT，并对 row5 存活 Plant 调 `Plant::Die`；R6E 恢复 row5 NORMAL。只清理 Plants，不清 row5 zombie/mower；不影响 ME/D6E/N6E/AQE/泳池。
- **小推车**：
  - 最终按用户反馈，把 R6E 的 `Board::Draw` → `LawnMower::Draw` 唯一调用（`0x41708F`）桥接。mode7 + 背景4时复制 0x44 字节 `LawnMower`，只在副本上把 `mPosY` 上移 8 px 再调原绘制（`0x458A80`）；其他情况直接用真实对象。
  - 真实小推车的 `mPosY`、`mRow`、50×80 攻击矩形和所有触发/判行逻辑未改。8 px 来自 R6E 列8/列0 的锚点差 92 px 与原版 RE 100 px 的相对差。
- **验证**：
  - 用户手动验收：R6E 网格/对齐、抛射物行判定、模式隔离、新建存档生命周期、六行实战；最终 8 px 小推车视觉上移手动验证成功。
  - 入口锁定/解锁仅在 **user4** 验证：10/10 可进入；9/10 显示原生挂锁/`?`、点击无效；user4 测试后恢复原 10/10 哈希。user1 未被 lock 测试改写。
  - user1/R6E 弹道：Starfruit 相邻行目标受伤，type-7 星体行随 Y 变化为 2→1→0 与 2→3→4→5；Cattail（用 PvZ Tools 强制放屋顶）同时命中 row0/row5 目标，type-8 spikes 行归属正确。正常屋顶 Cattail 种植规则未改。
  - 最终冻结仅把 `LEAFVZ_VERSION` 从 `alpha2.1.2.2` 改为 `alpha2.1.3.0`；09:17:37 安装后启动到标题页，日志确认版本、R6E record/limit78 与全部 R6E hooks 安装。游戏保持运行、PvZ Tools 未关闭。
  - **边界**：PvZ Tools 2.6.0 的“行=0、列=0”全场操作按原版屋顶五行遍历，会漏掉 R6E 第六行；把行设为6可单独种。该限制在修改器侧，本版未改修改器。
- **冻结构建**：
  - `bass.dll` SHA256 `D4F29687397F6546C2283DCE2928CDC4FE3A0801F0FC51CF15C6DF71B70E0C99`（1,790,117 字节）。
  - `pvzopt.cpp` SHA256 `6D8C5E174D0A8F7F892683FF1091B5CBA03D8F91C933AC04DABBA87E019DC40D`。
  - `main_el.pak` SHA256 `C18BF144BC113D24F8EDC71028F384086197A5436534D5397008C808124E3F07`（27,243,461 字节，2416 条目）。
  - exe 文件名补丁未变；原版 `BFB456FC...`，补丁后 `C8F7D869...`。
  - R6E 功能验收在最终功能源码上完成（当时工作版本串仍为 alpha2.1.2.2）；alpha2.1.3.0 构建只改版本串，重编译后启动烟测通过。

### alpha2.1.2.2 — Survival 5×4 与模式入口互迁

**做了什么**
- 入口布局：
  - `SURVIVAL` 页改为与 Limbo Page 相同的 5×4 紧凑网格：把 page0 的 y 公式参数从 `row*0x91+0x7D` 改为 `row*0x77+0x5D`。前两行原 10 个经典 Survival 不变：
    - 第 1 行：Day / Night / Pool / Fog / Roof；
    - 第 2 行：Day(Hard) / Night(Hard) / Pool(Hard) / Fog(Hard) / Roof(Hard)；
    - 第 3 行：DE / NE / PE / FE / RE；
    - 第 4 行：ME / AQE / MGE / ZGE / Advanced（Advanced 仍在最右下角）。
  - 20 格全部使用；没有新增入口。`SetChallengeCell` 只修改定义记录的 page/row/col：records 10/11/12/13/14 → page0 row2 col0..4；records 70/72/71/74/73 → page0 row3 col0..4。
  - Limbo Page 第 1、2 行保持原迷你游戏；原第 4 行的 DE/NE/FE/RE/ME 迁空。D6E(record75)/N6E(record76) 从 page0 迁到 page2 row2 col3/col4（原 MGE/AQE 位置）；Tree of Wisdom(record49) 继续被 N6E 盖住，Squirrel(record48) 位置不变。
  - D6E/N6E 在 Limbo Page 使用 page2 默认 frame/花瓶缩略图；存档/旗帜映射仍为 `game<user>_76.dat` / `game<user>_77.dat`（索引 75/76）。
- 挑战表仍为 77 条；`MapUnlockIndex` 覆盖 records 10/11/13/14、35..49、70..76，映射到 PE record12 的解锁条件；未改变 level/seq/背景/六行逻辑。
- 修复 page0 奖杯计数：
  - `0x455ba0(page)` 原始 page0 统计在自定义模式进入后会额外计入带旗数的 ME(seq71)/MGE(seq72)/AQE(seq73)，本档案显示为 13/10；官方无尽 helper 返回 `10-count = -3`（非 0 视为锁定），导致 page0 所有无尽入口误锁。
  - 新增 `PatchChallengeTrophyCount()` 在 `0x455ba0` 入口分流：page==0 时调用 `CountStockSurvivalTrophies(app)`，只统计 stock 10 个非无尽 Survival（seq1..5 进度 ≥5，seq6..10 进度 ≥10）；其他 page 恢复原序言并跳回 `0x455bb0`。恢复后顶部 `10/10` 正常、入口解锁。
- 长标题换行：
  - page0 enabled 标签长度 ≤22 使用原 offset 7；23..25 使用引擎 `(len/2 - 1)`，`Survival: Day` / `(Endless)`、`Survival: Aqua` / `(Endless)` 等；>25 使用 offset 10，ZGE → `Survival: Zen` / `Garden (Endless)`，MGE → `Survival: Mush` / `Garden (Endless)`。非 page0/disabled 保持原逻辑。
- 验证（user1 / 111）：
  - 10/10：page0 20 格与标签正常；Limbo Page 前两行不变，D6E/N6E 第 3 行末两格；从 Limbo 点击 N6E 日志为 `ModeNote seq=77`、`N6E start`、`bg=11 mode=6 appmode=13 rows=1,1,1,1,1,1`。
  - 9/10：临时将 `mChallengeRecords[0]`（Normal Day 5 旗）改为 0，并返回主菜单重进 Survival；顶部 9/10，page0 第 3/4 行均显示 `?`、不可用；恢复进度并重进后 10/10。测试只改运行内存，不写盘。
  - 测试后游戏停止，userdata 恢复到冻结前快照（31 个文件逐文件一致），`CurUser=111`；无 crash。
- 注意：
  - page0 原生只在记录数为 0 时画大挂锁；9/10 时已有旗数的 page0 禁用卡（NE/FE/RE、ME/AQE/MGE，以及原有 PE）显示 `?`+旗数，不显示大挂锁；逻辑上仍被禁用/不可进入。page2 强制挂锁 hook 不变。
  - page0 铺满 4 行后，第 4 行卡片命中区覆盖 `Back to Menu` 按钮上半部；实测点击按钮下半部可返回主菜单，点击上半部会命中 ME。此边界未改动。
  - D6E/N6E 在 Limbo Page 使用默认花瓶缩略图，不是 page0 的 Survival 缩略图。

**对第一次玩 PvZ 的人有什么帮助**
- 以后想玩的全部无尽与高级入口集中在同一页：`SURVIVAL` 前两行是经典 5 张地图（普通/Hard），第 3 行是官方无尽（DE/NE/PE/FE/RE），第 4 行是扩展的 Moon/Aqua/MushGarden/Zen Garden 无尽和管理器。
- 只需先拿到 10 个非无尽 Survival 奖杯，即可解锁这些入口和 Limbo Page 上剩余的小游戏/D6E/N6E；未满时卡片显示 `?`，不会误进。

### alpha2.1.2.1 — D6E / N6E 六行无尽直接入口

**做了什么**
- 入口布局：
  - Survival 页蓝框（page 0 row 2 col 0）新增 D6E 入口，标题 `Survival Day-6Rows (Endless)`；
  - 红框（page 0 row 2 col 1）新增 N6E 入口，标题 `Survival Night-6Rows (Endless)`；
  - 两卡使用 frame 10（复用 PE 的 Survival: Endless 缩略图）；Pool Endless、ZGE、Advanced 等原入口位置不变。
- 挑战表扩到 77 条：
  - record 75 / seq 76 = D6E；record 76 / seq 77 = N6E，位置分别为 page 0 row 2 col 0 / col 1。
  - 5 个真实表尾循环立即数 → `0x6A32D8`（77×0x18）；ChallengeScreen 构造循环尾（起点 `0x6A2BA8`）→ `0x6A32E0`；13 组可见性边界仍为 `0x6A3310`。
  - 4 个记录循环计数 → 0x4D（77）；ButtonPress id 上限 → 0x4C（允许 200..276）；flags 标签范围字节（两处）→ 0x4C。
  - `MapUnlockIndex` 扩为 70..76；D6E/N6E 与 ZGE/Advanced 同样映射到 PE record12（10 个非无尽 Survival 奖杯）。
  - challenge-completed 检查（0x454120）对 seq 71、72、73、75、76、77 返回 false，避免显示奖杯覆盖层。
  - Art Challenge Wall-nut 的 216 字节私有副本与 3 处数组基址重定向保持有效。
- 模式启动（复用现有 5077 D6E/N6E 语义）：
  - `ModeNote(76)`/`ModeNote(77)` 设置 `g_moonMode=5/6`，均返回 **base seq13**（与 5077 管理器的 D6E/N6E 启动方式相同）。
  - `FixBgForMode`：mode5 → 背景 **10（Day-6Rows）**，mode6 → 背景 **11（Night-6Rows）**；现有 `Bg6` 钩子给出六行（`rows=1,1,1,1,1,1`）以及 Day/Night 背景规则；未新增独立波次表。
  - 存档名（`FixSaveSeq`）mode5/mode6 + base13 → seq **76/77**（`game<user>_76.dat` / `game<user>_77.dat`）；旗帜序号（`FixFlagsSeq`）同样映射到 76/77。
  - 游戏内标题复用 base seq13 定义名（地址 `0x6A2CD4`）：D6E 时改为 `Survival Day-6Rows (Endless)`，N6E 时改为 `Survival Night-6Rows (Endless)`；离场恢复。
- 标题与分行：
  - 游戏内标题与需求原文完全一致（无多余空格）。
  - 因 Survival 卡片宽度固定，卡面记录名使用 `Survival Day- 6Rows (Endless)` / `Survival Night- 6Rows (Endless)`（在连字符后增加一个仅用于分行的空格），配合 page0 长标题 hook（从 index 10 找空格）显示为 `Survival Day-` / `6Rows (Endless)` 与 `Survival Night-` / `6Rows (Endless)`，两行都落在卡片标签内。
  - 卡片缩略图沿用 frame 10；未改 Survival 页布局、未改其他官方标签的分行逻辑。
- 验证（user1 / 111）：
  - 功能验证在工作构建（版本串仍为 `alpha2.1.2.0`，代码与最终版仅版本串不同）上完成：
    - 10/10：D6E/N6E 显示名称与缩略图并解锁；点击后日志出现 `mode: ModeNote seq=76`、`D6E start`、`bg=10 mode=5 appmode=13 rows=1,1,1,1,1,1`，以及 `seq=77`、`N6E start`、`bg=11 mode=6 appmode=13 rows=1,1,1,1,1,1`；过渡标题分别为两个完整标题。
    - 9/10：内存临时把 user1 的 `mChallengeRecords[0]`（Survival Day 5 旗）改为 0，重进 Survival 页后 D6E/N6E 显示原生挂锁与 `?`；点击后日志新增 0 行；恢复为 5 并重进页面后 10/10 与两卡恢复。
    - 标题指针核对：D6E 激活时 `0x6A2CD4` → `Survival Day-6Rows (Endless)`；N6E 激活时 → `Survival Night-6Rows (Endless)`。
  - 最终冻结：
    - `LEAFVZ_VERSION` 改为 `alpha2.1.2.1` 后重新编译、部署；启动日志出现 `LeafVZ alpha2.1.2.1 worker start`、`limit77: D6E/N6E record written ...`、`limit77: challenge limit raised to 77 ...`。
    - 最终 2.1.2.1 又做了启动烟测：D6E/N6E 均可进入，日志分别为 `ModeNote seq=76` / `seq=77` 及对应 `bg=10` / `bg=11` 六行 Board。
    - 最终 `bass.dll` SHA256 `062E050B...`（1,781,511 B）；`pvzopt.cpp` SHA256 `38F61E7B...`；`main_el.pak` 仍为 `0E5F3CA5...`（26,165,360 B，2415 条）；exe 补丁仍为 `C8F7D8...`。
  - 新稳定/回退技能：`pvz-mod-alpha2-1-2-1-stable`；上一稳定版 `pvz-mod-alpha2-1-2-0-stable`。最终只更换 `bass.dll`；回退到 2.1.2.0 时恢复旧 `bass.dll` 即可（pack 与 exe 相同）。
  - 测试结束后游戏停止；userdata 按测试前最新快照恢复（30 个文件，逐文件哈希一致），`CurUser=111`；无 crash。
  - 验证素材：`verification-alpha2.1.2.1_survival_10of10.png`、`verification-alpha2.1.2.1_survival_9of10_locked.png`、`verification-alpha2.1.2.1_d6e_title.png`、`verification-alpha2.1.2.1_n6e_title.png`、`verification-alpha2.1.2.1_d6e_start.png`、`verification-alpha2.1.2.1_n6e_start.png`、`verification-alpha2.1.2.1_d6e_chooser.png`、`verification-alpha2.1.2.1_n6e_chooser.png`、`verification-alpha2.1.2.1.log`。其中 9/10、标题过渡与 chooser 图来自代码相同的工作构建；10/10 页与两张 start 图来自最终 2.1.2.1。

**对第一次玩 PvZ 的人有什么帮助**
- 完成 10/10 生存奖杯后，不需要先开 Advanced 管理器、再新建自由存档，直接在 `SURVIVAL` 第 3 行第 1、2 列就能分别进入六行白天/夜晚无尽（D6E/N6E）。
- 这两个入口与 ZGE、Advanced 共用同一套 10/10 解锁规则；未满 10/10 时都会挂锁，不会误入。
- 卡片上会按连字符折成两行显示；进入关卡后仍显示完整标题 `Survival Day-6Rows (Endless)` / `Survival Night-6Rows (Endless)`。

### alpha2.1.2.0 — 禅境花园无尽（ZGE）、1400×600 温室底图与 Advanced 移位

**做了什么**
- 温室背景与呈现：
  - 使用用户提供的 1400×600 新温室（Zen Garden / Greenhouse）底图替换原 800×600 温室图；原 800×600 内容在新图中从 x=220 开始（新图左侧多 220 px 场景、右侧多 380 px）。`main_el.pak` 覆盖 `images\Background_Greenhouse.jpg`（207,100 B，SHA256 `CF3D5E2F...`）；条目数保持 2415，当前 `main_el.pak` SHA256 `0E5F3CA5...`（26,165,360 B）。
  - 温室背景（IMAGE_BACKGROUND_GREENHOUSE / 背景 7）改走标准 1400×600 分支 `0x41648b`（x=-220）；主菜单 Zen Garden 与 ZGE 都使用这一标准呈现，AQE/MGE 继续标准 x=-220。只有主菜单 Zen Garden 的 Aquarium / Mushroom Garden 场景继续从源图第 334 像素开始（x=-333）。分派仍由 `Board::DrawBackdrop` 特殊分支 `0x41649e` 中的 `PatchAquariumMushroomBackgroundPresentation` 完成。
  - `main_el.pak` 中 5077 的 `background7.jpg` / `background8.jpg` 与 AQE/MGE 的 1400×600 图继续保留；本版新增覆盖的是 `Background_Greenhouse.jpg`。原始新温室图保存在 `bg-sources\Background_Greenhouse-1400x600.jpg`。
- 入口布局：
  - 将 `Advanced...` 从 Survival 页 page 0 row 2 col 3（原红框）移到 page 0 row 2 col 4（蓝框；第 3 行第 5 列）。
  - 在原红框位置（page 0 row 2 col 3；第 3 行第 4 列）新增 ZGE 入口，标题 `Survival: Zen Garden (Endless)`；缩略图复用 PE 的通用 Survival: Endless 图（frame 10）。
- ZGE 模式：
  - 新挑战定义记录索引 74 / seq 75；挑战表从 74 条扩展到 75 条，按钮数组循环、计数、ButtonPress id 上限、flags 显示范围、可见性分组与锁定映射同步扩展。
  - `ModeNote(seq=75)` 设置 `g_moonMode=4`，以 Day Endless（GameMode 11）为底启动；`FixBgForMode` 返回背景 7，由原版背景 7 分支初始化 5 路草坪（`mPlantRow={1,1,1,1,1,0}`）与 Day 属性（非夜晚/非水池/非屋顶/非墓地），生存波次生成器按温室背景对应的 Day 规则出怪。
  - 存档名映射为 `game<user>_75.dat`；旗帜数/最佳记录写入挑战记录索引 74；游戏内标题临时替换 seq 11 的定义名，离开后恢复。
  - 解锁条件与 Advanced 相同：`MapUnlockIndex` 把记录索引 70..74 映射到 PE 索引 12，完成 10 个非无尽 Survival 模式后解锁，否则显示 `?` + 原生挂锁且不可进入。
- 相关修复：
  - 挑战表扩容会占用 0x6A3260 起的原版 `gArtChallengeWallnut[6][9]` 数据。旧扩展把三处数组基址（0x424A0A / 0x424CEE / 0x424E46）误当作“表尾”改到了表尾，导致 Art Challenge Wall-nut 读取错位。本版在写记录前复制 216 字节到私有内存，并将三处基址改指副本；官方 Art Challenge Wall-nut 恢复原始 6×9 种子布局。
  - 删除旧的 `0x42F7A0` 早期 Advanced 拦截 hook。它把 ButtonPress 的记录索引（EBX=id-200）与 74 比较：Advanced 实际是索引 73，因此此前从未拦截 Advanced；但 ZGE 的记录索引 74 会被错误导向 Advanced 管理器。现在所有卡片都走正常的 teardown + StartChallenge 路径。
  - 挑战屏 page 0 长标题分行：官方逻辑固定从下标 7 找空格，导致 ZGE 标签成为 `Survival:` / `Zen Garden (Endless)`，第二行超宽。新增 `0x42EBD9` 处条件 hook：名称长度 >25 时改为从下标 10 找空格，ZGE 标签变为 `Survival: Zen` / `Garden (Endless)`（与 MGE 等长风格）；官方标签（最长 22）与其它页面保持原逻辑。
  - 挑战表上限细节：5 个真实表尾循环立即数→0x6A32A8；ChallengeScreen 构造循环尾（起点 0x6A2BA8）→0x6A32B0；13 组可见性循环边界保持 0x6A3310；4 个计数 0x4A→0x4B；ButtonPress id 上限 0x49→0x4A；flags 标签范围 0x48→0x4A。
- 锁定/解锁验证（user1 / 111）：
  - 10/10：Survival 页顶部 10/10；ZGE 与 Advanced 均显示完整标题/缩略图；点击 ZGE 后日志出现 `mode: ModeNote seq=75`、`mode: ZGE start`、`mode: board=... bg=7 mode=4 appmode=11 rows=1,1,1,1,1,0`。
  - 9/10：在运行中把 user1 的 `mChallengeRecords[0]`（Survival Day 的 5 旗记录）临时设为 0，顶部变 9/10；退出并重新进入 Survival 页后，`Survival: Endless`、ZGE、Advanced 都显示原生挂锁与 `?`；点击锁定的 ZGE/Advanced 没有新增模式或管理器日志（被拦截）。Advanced 悬停提示“Earn 1 more survival trophy to unlock”。
  - 恢复：把 `mChallengeRecords[0]` 改回 5，重新进入 Survival 页，顶部恢复 10/10，ZGE/Advanced 恢复标题与缩略图；点击 ZGE 再次进入模式。测试结束后从 user1 完整快照恢复 userdata，`CurUser` 恢复 111，游戏已停止；user1.dat 与 endless 存档哈希与测试前一致。
- 冻结：
  - 源码中的 `LEAFVZ_VERSION` 已改为 `alpha2.1.2.0`；最终 `bass.dll` SHA256 `8BBF832D...`（1,780,309 B）；`pvzopt.cpp` SHA256 `10FFCB35...`；`main_el.pak` SHA256 `0E5F3CA5...`（26,165,360 B，2415 条）；`PlantsVsZombies.exe` 补丁未变（`C8F7D8...`）。
  - 新稳定/回退技能 `pvz-mod-alpha2-1-2-0-stable`；上一稳定版 `pvz-mod-alpha2-1-1-stable`。回退到上一版需同时换回 `bass.dll`（`1D44F2...`）与 `main_el.pak`（`24C22A...`，26,118,116 B），exe 不变。
  - 验证素材：`verification-alpha2.1.2.0_survival_10of10.png`、`verification-alpha2.1.2.0_survival_9of10.png`、`verification-alpha2.1.2.0_locked_click.png`、`verification-alpha2.1.2.0_zge_start.png`、`verification-alpha2.1.2.0.log`。

**对第一次玩 PvZ 的人有什么帮助**
- 完成 10/10 生存奖杯后，`SURVIVAL` 第 3 行第 4 列会出现新的 `Survival: Zen Garden (Endless)`：以温室为背景、5 路草坪、白天规则的无尽模式；第 3 行第 5 列仍是 Advanced 管理器。
- 新温室图在 16:9 窗口下完整呈现（标准 x=-220）；主菜单 Zen Garden 的温室也使用同一张新图。
- ZGE 和 Advanced 一样需要 10/10 奖杯解锁；未满 10/10 时两者都会显示 `?` 与挂锁，点击无效。

### alpha2.1.1 — AQE/MGE 1400×600 背景与水路行逻辑修复

**做了什么**
- 背景美术与呈现：
  - 使用重绘的 1400×600 水族馆（Aquarium）与蘑菇园（Mushroom Garden）背景：在 800×600 原图左侧增加 333 px、右侧增加 267 px，补全 16:9 画面。
  - AQE 与 MGE 使用其他无尽场地的标准 1400×600 呈现（引擎普通背景分支 `0x41648b`，x=-220）；可见宽度仍由当前窗口宽高比经 1068×600 画布与 Blt 裁切决定。
  - 仅主菜单 Zen Garden 的 Aquarium / Mushroom Garden 场景从源图第 334 像素开始显示（x=-333）；温室（greenhouse）在 alpha2.1.1 时继续 x=0（alpha2.1.2.0 起温室改用新 1400×600 图并走标准 x=-220，见上节）。分派在 `Board::DrawBackdrop` 的特殊背景分支 `0x41649e` 实现（alpha2.1.1 时 Greenhouse → x=0；GameMode 43 → x=-333；其余 → `0x41648b`）。
  - `main_el.pak` 覆盖 `images\aquarium1.jpg`（300,813 B，SHA256 `139DD957...`）与 `images\Background_MushroomGarden.jpg`（417,650 B，SHA256 `CE63CCB2...`）；条目数仍为 2415，当前包 SHA256 `24C22A14...`（26,118,116 B）。
- AQE 地图逻辑修复：
  - AQE 保持 6 路，目标行类型为 `mPlantRow = {1,1,2,2,1,1}`，即第 3、4 路（0-based 行 2、3）为水路。
  - 原因：D6E/N6E 的背景行跳转钩子位于 `0x40a64b`，其中多了一条 `cmp eax,8; je 0x40a667` 的短路。`0x40a667` 的池子行写入依赖 `0x40a654` 先把 ECX 设为 2（PLANTROW_POOL）；短路跳过这条赋值，导致行 2/3 写入陈旧 ECX，实际得到无效行类型并被当作草坪。移除该短路后，背景 8 回到 `0x40a650`→`0x40a654`→`0x40a667` 原路径并正确写入 2。
  - 补充 `StageHasPool` / 已合并的 `StageHas6Rows`（`0x41c0d0`）hook：背景 2/3 仍返回 true；背景 8 且 app GameMode 11（AQE）也返回 true；保留 ECX/EDX，Zombiquarium（23）与 Zen Garden Aquarium（43）保持原行为。
  - 修复后选卡、水池提示、格子类型与 6 行场地判定按水池关卡工作；最终日志出现 `rows=1,1,2,2,1,1`，用户手动复核无问题。
- MGE：
  - 核对结果：仍为 Night Endless（GameMode 12）、背景 6、5 路草坪（`mPlantRow={1,1,1,1,1,0}`），无水池行；不需要修改。背景改用重绘的 1400×600 蘑菇园图。
- 验证与冻结：
  - 工作构建在测试档案下由用户手动测试；日志 08:03:36、08:04:58、08:05:01 均显示 `bg=8 mode=3 appmode=11 rows=1,1,2,2,1,1`；用户在 2026-12-19 确认“目前没什么问题了”。
  - 最终 alpha2.1.1 仅把 `LEAFVZ_VERSION` 从 alpha2.1.0.2 改为 alpha2.1.1 后重建（`bass.dll` SHA256 `1D44F27350DCB0575BB2FF35DE394522555E8A8977D5A675E3D3FE38CE36822F`）；功能代码与验证用构建一致，不再重复进游戏测试。
- 归档/回退：新稳定技能 `pvz-mod-alpha2-1-1-stable`；`bass.dll` 与 `main_el.pak` 均有更新，回退到 alpha2.1.0.2 时必须同时替换两者；exe 的 12 字节补丁不变。总回退见 `pvz-mod-nativescreen-stable\ROLLBACK.md`。

**对第一次玩 PvZ 的人有什么帮助**
- 16:9 玩家看到完整的水族馆/蘑菇园画面，不再是左侧 4:3 加右侧空白；场景更完整，更容易分辨道路和水面。
- AQE 的第 3、4 路现在真的按水路工作：水面需要睡莲等水生植物，选卡没有水生植物时游戏会像原版泳池关卡一样提醒；新手可以直接从画面和规则判断该怎么布阵。
- MGE 仍是 5 路草坪，不会凭空出现第 6 路；背景与原版 Night Endless 规则一致。

### alpha2.1.0.2 — Squirrel 入口可见

**做了什么**
- 将 Limbo Page 原 Zen Garden 格（page 2 row 1 col 2；第 2 行第 3 列，图中蓝框）改为原版隐藏小游戏 **Squirrel** 的入口。
- 实现：保留 Zen Garden 记录（索引 42）；把原本压在 Intro（索引 71，现为 MGE）下方的 Squirrel 记录（索引 48 / seq 49，原为 page 2 row 2 col 3）移到 page 2 row 1 col 2，并显式将其名称设为 `Squirrel`。按钮按记录索引顺序加入并绘制，因此索引 48 的 Squirrel 按钮覆盖同格索引 42 的 Zen Garden，显示和点击都由 Squirrel 接管。
- 入口标题和游戏内标题都来自 Squirrel 记录：按钮显示 `Squirrel`；进入关卡后底部显示 `Squirrel` 与 `0/7 SQUIRRELS`，场地为 Day 背景、满场 Wall-nuts。入口缩略图使用 Squirrel 记录自带图标（索引 10）。
- Squirrel 的记录索引 48 仍在统一的 PE 解锁映射范围内，因此与其他 Limbo Page 小游戏相同：完成 10 个非无尽 Survival 模式后才解锁；未解锁时仍显示原生挂锁。Zen Garden 本体仍可从主菜单 `ZEN GARDEN` 进入。
- 只修改 `bass.dll`；`main_el.pak`、exe 的 12 字节补丁和 properties 均未变。
- 版本号 `alpha2.1.0.2`。
- 验证：Squirrel 功能工作构建以 user4（10/10）确认入口更名、`mode: Squirrel start`、Day 满场 Wall-nuts 与 `Squirrel`/`0/7 SQUIRRELS`；无 crash。最终构建将版本串改为 `alpha2.1.0.2` 后重新编译/部署，按用户要求未再进入游戏复测。
- 归档/回退：DSH 合法技能 `pvz-mod-alpha2-1-0-2-stable`；上一稳定版 `pvz-mod-alpha2-1-0-1-stable`；更早 `pvz-mod-alpha2-1-0-stable`、`pvz-mod-alpha2-0-0-1-stable`、`pvz-mod-alpha1-2-1-stable`、`pvz-mod-alpha1-2-0-stable`；总回退说明见 `pvz-mod-nativescreen-stable\ROLLBACK.md`。

**对第一次玩 PvZ 的人有什么帮助**
- 想找原版隐藏小游戏的人：Limbo Page 第 2 行第 3 列（原 Zen Garden）现在就是 Squirrel；进入后用铲子挖开满场 Wall-nuts 找 7 只松鼠。原版最终版没有松鼠精灵，所以松鼠移动时不可见，这是原版素材缺失。

### alpha2.1.0.1 — Advanced / Limbo Page 解锁条件与挂锁效果

**做了什么**
- `Advanced...`（Survival 页，seq 74）不再强制解锁；它与 PE（Survival: Pool (Endless)，seq 13 / 记录索引 12）共享同一原生解锁状态：完成 5 个普通 + 5 个 Hard 共 10 个非无尽 Survival 模式后解锁，否则显示 `?` 和挂锁、无法进入。
- 将同一条件扩展到 Limbo Page 的全部可见小游戏：4 个官方 Survival Endless（Day/Night/Fog/Roof）、全部 page 2 基础小游戏、ME/MGE/AQE 和旧的 Advanced；记录索引集合为 `{10,11,13,14} ∪ [35..49] ∪ [70..73]`，在挑战锁定 helper `0x42E440` 中映射到 PE 索引 12。48/49 的底层记录也被纳入，避免从被覆盖的底层入口绕过。
- 修复挂锁绘制：原版 `ChallengeScreen::DrawButton` 在入口已有奖杯/旗数记录时不画挂锁；本版在 `0x42EE69` 加入 hook，使 Limbo Page（定义页 2）中处于 `mDisabled` 的入口直接走原生挂锁绘制分支 `0x42F0C0`，并跳过奖杯/旗数覆盖层。解锁后恢复原版显示。
- 只修改 `bass.dll`；`main_el.pak`、exe 的 12 字节 `main.pak`→`main_el.pak` 补丁和 properties 均未变。
- 版本号 `alpha2.1.0.1`。
- 验证：最终构建以 user4 的 9/10 状态确认 Advanced/PE 锁定、Limbo Page 20 个入口全部挂锁；10/10 状态确认全部解锁、Advanced... 打开管理器；无 crash。D6E/N6E 与 5077 管理器功能继承 alpha2.1.0 的验证。
- 归档/回退：DSH 合法技能 `pvz-mod-alpha2-1-0-1-stable`；上一稳定版 `pvz-mod-alpha2-1-0-stable`；更早 `pvz-mod-alpha2-0-0-1-stable`、`pvz-mod-alpha1-2-1-stable`、`pvz-mod-alpha1-2-0-stable`；总回退说明见 `pvz-mod-nativescreen-stable\ROLLBACK.md`。

**对第一次玩 PvZ 的人有什么帮助**
- 把 5 个普通 + 5 个 Hard 非无尽生存模式（共 10 个奖杯）作为统一门槛：通关后 Advanced... 和 Limbo Page 的所有小游戏一起解除挂锁；在此之前点击锁定的入口不会误入关卡。

### alpha2.1.0 — 原版资源、单 main_el.pak 与 D6E/N6E 六行背景

**做了什么**
- 加入 5077 A/B（`Day-6Rows` 内部背景 10、`Night-6Rows` 内部背景 11）的完整六行背景支持：`Background_Init`、`ImportImages`、`DefineMoreBackground` 及行数/僵尸进入/裁剪/夜晚/雾/墓碑/巨大波等分支钩子；默认 Day Create 的底层背景修正为 0。
- 基础资源纠正为原版 `pak\原\main.pak` 解包集（`PvZ_Tools_v2.6.0\6b259971`），不再使用红版 `pak\红`（`63063904`）。原版 2413 个基础文件 + 5077 `background7/8` + 带 BACKGROUND7/8 的 `resources.xml` + 原版 `LawnStrings.txt` 重新打包为 `main_el.pak`（2415 个条目，25,652,009 字节）。
- 单 pak 化：游戏根由 `main_el.pak` 提供 images/compiled/data/particles/reanim/sounds 与 properties 资源；`main.pak` 不存在，`main.pak.bak` 保留为原版备份；loose 资源目录与松散清单移出。
- 让游戏读取 `main_el.pak`：修改 `PlantsVsZombies.exe` 中唯一一处 `main.pak` 文件名（文件偏移 `0x2712A8`，12 字节 → `main_el.pak\0`），其余 exe 未动；原版 exe 已备份。
- 管理器生命周期按 5077 改为原生模态：`Screen::WaitForResult` / `SetResult`；Create/Load 返回 1001 后直接启动；Close 返回 1000 并通过 `WM_APP+0x55` 延迟，`WM_TIMER 0x5B58` 120ms 后重建 ChallengeScreen。旧的手动移除 manager Screen 流程导致的间歇 ntdll 堆锁/访问冲突由此替换。
- 版本号 `alpha2.1.0`；DLL 与已验证的 `alpha2.0.0.2-dev`（08BB）功能相同，仅改版本字符串。
- 验证：无 loose 资源、无 `main.pak`、仅 `main_el.pak` 启动；管理器 List/Create 原版贴图；`Day-6Rows`（T51）与 `Night-6Rows`（T52）进入对应六行背景；无 crash；测试未生成 `.dat`；用户 `1.dat`/`1111.dat` 哈希未变。
- 归档/回退：DSH 合法技能 `pvz-mod-alpha2-1-0-stable`（完整源码、DLL、pak、原版 exe、发布 zip）；上一版 `pvz-mod-alpha2-0-0-1-stable`；总回退说明见 `pvz-mod-nativescreen-stable\ROLLBACK.md`。

**对第一次玩 PvZ 的人有什么帮助**
- 在 `SURVIVAL → Advanced...` 里直接管理无尽自由存档；新建存档时可选择 `Day-6Rows` / `Night-6Rows` 等 12 个背景。贴图和画风沿用原版 pak，不会看到被替换的红版资源。

### alpha2.0.0.1 — 5077 Endless 原生 Screen 管理器

- 管理器从旧自绘/GDI+ 页面升级到 5077 原生 Screen 与游戏字体管线：5077 虚表、`ShowTextA/ShowTextB`、Update/Draw/MouseUp/MouseWheel。
- List 页 10 行滚动、Load/Lock/Rename/Delete/Create A New Save/Close；Create 单页滚动 0..700，含 Save Name、Use Mode I/II/EndlessSet、12 个背景、SetFlags、四个勾选、Define Sun、33 项僵尸网格、Create。
- 接线：InitGrave/Fogable/InitZombies、Zombie List → `board+0x54D4`、Close 文本对齐、NameDialog 非法输入队列弹窗。
- 本版只注入 `bass.dll`，不修改 exe，没有 `main_el.pak` 和六行背景；它是 alpha2.1.0 的上一稳定版与回退目标。

### beta1.0.0 — 鼠标灵敏度修改项
**做了什么**
- 在游戏自带的 `OPTIONS` 对话框里，紧接原有的 4 项（Music / Sound FX / 3D Acceleration / Full Screen）下方加入 `MOUSE` 行。
- 由 **滑块 + 数字框** 组成：
  - 滑块：`0.20x ~ 4.00x`（`1.00x` = 原版手感），拖动即时生效；
  - 数字框：可直接输入（如 `2.5`、`0.8`），回车生效、Esc 取消，超出范围自动夹紧；
  - 当前值以 `x0.75` 这样的分数显示。
- 值写入注册表 `MouseSensitivity`（`75` = 1.00x，`200` = 2.00x，范围 20~400）。
- 只在游戏窗口激活时调整鼠标位移；切出游戏窗口立即恢复系统 1:1。

**热修（alpha1.2.0 修正）**
- 修正存档文件名里的“用户编号”参数：`0x4568D0`（生成 `userdata\game%d_%d.dat`，第一个 %d 来自 ECX）的跳板原来调用 `FixSaveSeq` 后没有恢复 ECX（被 C 函数覆盖成 `g_moonMode`），导致普通模式的存档被写成 `game0_13.dat`。
- 跳板改为 `push ecx; push edx; … call FixSaveSeq … pop edx; pop ecx`；已验证重新生成的存档名回到 `game1_*.dat`。
- 已把误存的 `game0_13.dat` 重命名回 `game1_13.dat`（Pe 存档）。
**遮罩修正（勾选框外露问题）**
- 原生 Checkbox 由游戏自己绘制，不会裁剪到列表视口；之前滚动到中间位置时，TEC PAUSE 的标签已被视口遮住，但勾选框仍会画在列表下方（截图里的绿勾外露）。
- 现在加了 `TecRowVisible()`：只有当 TEC PAUSE 的勾选框**完整**落在视口内（`kViewY0..ViewBottom()`）时才显示勾选框，标签也按同一条件显示/隐藏；行列可点击判定同样使用该条件。
- 为让最后一行滚到底时勾选框能完整显示，内容高度 `kContentH` 从 234 增加到 242（多给 8 像素滚动余量）。滚到底时标签与勾选框一起出现，中间位置两者都隐藏（已截图验证）。
**对第一次玩 PvZ 的人有什么帮助**
- 新玩家常见的问题是鼠标太“钝”或太“飘”：阳光掉落、种卡位置、铲子/坚果保龄球都要点准，默认速度未必适合高 DPI 鼠标或手小的玩家。
- 先在 OPTIONS 里把 `MOUSE` 调到“顺手”，之后选卡、点阳光、摆植物都会明显更稳，减少“点歪/没点到”的挫败感，这比一上来先学阵容更基础。
- 数字框可以直接输入整数，不用反复拖；不会改坏系统鼠标设置，退出游戏无残留。

---

### beta1.1.0 — 窗口大小修改项
**做了什么**
- 在 OPTIONS 里新增 `WIN SIZE` 下拉：固定 **16:9** 的 5 档高度（600 / 720 / 900 / 1080 / 1440）。
- 仅在**窗口模式**下可用；全屏时该项置灰（全屏交给游戏原本的 Full Screen）。
- 切换后立即 `SetWindowPos` 改变客户区大小，并重算 DirectDraw 画面输出，窗口重启后依然生效（写入注册表 `WindowW / WindowH`）。

**热修（alpha1.2.0 修正）**
- 修正存档文件名里的“用户编号”参数：`0x4568D0`（生成 `userdata\game%d_%d.dat`，第一个 %d 来自 ECX）的跳板原来调用 `FixSaveSeq` 后没有恢复 ECX（被 C 函数覆盖成 `g_moonMode`），导致普通模式的存档被写成 `game0_13.dat`。
- 跳板改为 `push ecx; push edx; … call FixSaveSeq … pop edx; pop ecx`；已验证重新生成的存档名回到 `game1_*.dat`。
- 已把误存的 `game0_13.dat` 重命名回 `game1_13.dat`（Pe 存档）。
**对第一次玩 PvZ 的人有什么帮助**
- 默认窗口往往太大或太小。新玩家可以选“刚好填满自己屏幕、又不用全屏”的大小：一边看攻略/聊天，一边玩；也能把画面放大到看得清植物卡片和僵尸血条。
- 大屏笔记本/小屏老电脑都有一档适合自己，不用去改分辨率或折腾兼容性选项，降低“进游戏第一步就卡住”的概率。

---

### beta1.1.1 — 窗口比例修改项
**做了什么**
- 在 OPTIONS 里新增 `WIN RATIO` 下拉：`16:9` / `16:10` / `4:3`。
- 选定比例后，窗口宽度由“高度 + 比例”自动算出（例如 16:10 + 1080 → 1728×1080；4:3 + 900 → 1200×900）。
- 同时修正画面裁切/填充与鼠标坐标换算，保证 **点哪里就是哪里**（不因比例不同而点偏）。
- 写入注册表 `WindowRatio`。

**热修（alpha1.2.0 修正）**
- 修正存档文件名里的“用户编号”参数：`0x4568D0`（生成 `userdata\game%d_%d.dat`，第一个 %d 来自 ECX）的跳板原来调用 `FixSaveSeq` 后没有恢复 ECX（被 C 函数覆盖成 `g_moonMode`），导致普通模式的存档被写成 `game0_13.dat`。
- 跳板改为 `push ecx; push edx; … call FixSaveSeq … pop edx; pop ecx`；已验证重新生成的存档名回到 `game1_*.dat`。
- 已把误存的 `game0_13.dat` 重命名回 `game1_13.dat`（Pe 存档）。
**对第一次玩 PvZ 的人有什么帮助**
- PvZ 的原生画面是 4:3 的“设计”，很多老显示器/投影是 16:10 或 4:3。选对比例后画面不会被硬拉宽，卡牌文字、僵尸头部不会变形，鼠标点击位置也仍然准确。
- 新手最容易因为“画面变形/按钮对不上”以为游戏坏了；这一项让游戏适配自己显示器，界面端正、点击正确，学习操作不需要去想“为什么点歪了”。

---

### beta1.1.2 — 窗口拉伸修改项
**做了什么**
- 将原来固定 16:9 的 `WIN SIZE` 升级成 **`PIXEL`（像素高度）** 下拉：600 / 720 / 900 / 1080 / 1440，并和 `WIN RATIO` 组合使用：`宽度 = 高度 × 比例`。
- 改动窗口尺寸时会重新计算画面拉伸（DirectDraw Blt 的源区域/目标客户区），画面按比例放大缩小（比如 4:3 取 800 宽、16:10 取 960 宽），**不花屏、不裁切、不残留上一帧**。
- 鼠标输入继续按新的客户区换算，保证拉伸后点击位置准确。
- 写入注册表 `WindowW / WindowH / WindowRatio`。

**热修（alpha1.2.0 修正）**
- 修正存档文件名里的“用户编号”参数：`0x4568D0`（生成 `userdata\game%d_%d.dat`，第一个 %d 来自 ECX）的跳板原来调用 `FixSaveSeq` 后没有恢复 ECX（被 C 函数覆盖成 `g_moonMode`），导致普通模式的存档被写成 `game0_13.dat`。
- 跳板改为 `push ecx; push edx; … call FixSaveSeq … pop edx; pop ecx`；已验证重新生成的存档名回到 `game1_*.dat`。
- 已把误存的 `game0_13.dat` 重命名回 `game1_13.dat`（Pe 存档）。
**对第一次玩 PvZ 的人有什么帮助**
- 4K/2K 屏上窗口太小看不清、老屏幕上窗口太大超出屏幕——按“像素高度”选档位，配合比例，一次调好就能得到清晰、填满屏幕的画面。
- 画面拉伸后卡牌、阳光数字、僵尸细节更大，新玩家识别植物/读数字更轻松；不会因为缩放导致“点不中/显示不全”而不明所以。

---

### alpha1.0.0 — 逆向工程：设置子菜单嵌入游戏本体
**做了什么**
- 前一阶段的设置项虽然画在 OPTIONS 里，但底层是“钩 `NewOptionsDialog::Draw` 后自己贴图/自绘”（外加独立透明小窗、自建字体条与滑条贴图、自写的鼠标命中）。
- 本版本逆向出游戏 OPTIONS 对话框的原生控件表（Slider / ComboBox / Label 等），改为创建**真正的 Sexy Widget**：
  - `MOUSE` 灵敏度 = 原生滑块 + 数字框；
  - `WIN RATIO` / `PIXEL` = 原生下拉（弹出列表与游戏同一套字体/贴图）；
  - 增加“可滚动子菜单”：内容超出时可用滚轮/滚动条上下滚，滚动视口外不响应点击（不会误触）；
  - 所有绘制与输入都走游戏自己的控件系统，不再需要外部窗口与自绘图元。
- 通过 60fps 逐帧验证：无闪烁、无错位、无越界、无悬空残影。

**热修（alpha1.2.0 修正）**
- 修正存档文件名里的“用户编号”参数：`0x4568D0`（生成 `userdata\game%d_%d.dat`，第一个 %d 来自 ECX）的跳板原来调用 `FixSaveSeq` 后没有恢复 ECX（被 C 函数覆盖成 `g_moonMode`），导致普通模式的存档被写成 `game0_13.dat`。
- 跳板改为 `push ecx; push edx; … call FixSaveSeq … pop edx; pop ecx`；已验证重新生成的存档名回到 `game1_*.dat`。
- 已把误存的 `game0_13.dat` 重命名回 `game1_13.dat`（Pe 存档）。
**对第一次玩 PvZ 的人有什么帮助**
- 所有设置都在游戏自己的 `OPTIONS` 里，**长着和游戏其余菜单一模一样的样子**：字体、按钮、下拉箭头、滚动条都是游戏风格。新手不需要找配置文件、不用记注册表、不用懂“DLL/工具”是什么，打开游戏 → Options 就能看到全部。
- 原生控件的交互和游戏一致（鼠标滚轮、点击命中、悬停高亮都按游戏规则），不存在“点了没反应/要按住不放”的怪操作。
- 设置项集中、可滚动、不会摔出对话框：新玩家可以放心地一项项试，调错了再调回来，降低因为“设置太专业看不懂”放弃的门槛。

---

### alpha1.1.0 — 添加 ME（Survival: Moon (Endless)）
**做了什么**
- 在“小游戏 → Limbo 页”的原 `Upsell` 入口上加入新挑战 **ME = Survival: Moon (Endless)（夜晚屋顶无尽）**：
  - 场地/逻辑沿用**屋顶无尽（RE）**，但场景背景换成夜晚屋顶（IMAGE_BACKGROUND6BOSS，带月亮/星星/夜晚屋顶），**不是**僵王博士的复仇：不触发 BOSS 机制；
  - 启动时从原 RE 定义动作重定向到新种子，标题显示 `Survival: Moon (Endless)`；菜单里原 RE 的 `Survival: Roof (Endless)` 保持原样（只在游玩期间临时借用显示名，离开即还原）；
  - 使用**独立存档** `game1_71.dat`，与 RE 的 `game1_15.dat` 互不影响；
  - 旗帜数（`N flags`）也记在 ME 自己的条目上，菜单显示与游戏内“flags completed”一致；
  - 5 条路（不会在虚构的第 6 路出怪）。

**热修（alpha1.2.0 修正）**
- 修正存档文件名里的“用户编号”参数：`0x4568D0`（生成 `userdata\game%d_%d.dat`，第一个 %d 来自 ECX）的跳板原来调用 `FixSaveSeq` 后没有恢复 ECX（被 C 函数覆盖成 `g_moonMode`），导致普通模式的存档被写成 `game0_13.dat`。
- 跳板改为 `push ecx; push edx; … call FixSaveSeq … pop edx; pop ecx`；已验证重新生成的存档名回到 `game1_*.dat`。
- 已把误存的 `game0_13.dat` 重命名回 `game1_13.dat`（Pe 存档）。
**对第一次玩 PvZ 的人有什么帮助**
- 新玩家不用先通关冒险模式才能碰到“无尽”：进入 Mini-Games → 第 3 页（Limbo Page）即可看到并直接开始 ME。
- 它和原版生存无尽规则一致（选卡、种阳光、一波接一波），但画面上是夜晚屋顶，既熟悉又有一点新鲜感；对新手来说“玩一局无尽试试”是一个非常快的正反馈——不用记复杂的关卡目标。
- 独立存档：新手随便试、玩坏了也不影响原版 RE 的记录；菜单直接显示已存活旗数，有明确目标（“再撑一面旗”）。

---

### alpha1.1.1 — 添加 MGE（Survival: MushGarden (Endless)）
**做了什么**
- 在“小游戏 → Limbo 页”的原 `Intro` 入口上加入新挑战 **MGE = Survival: MushGarden (Endless)（蘑菇园无尽）**，标题 `Survival: MushGarden (Endless)`（菜单格内因长度换成两行 `Survival: Mush` / `Garden (Endless)`，字号比普通格略小以适应格子）。
- 玩法以 **NE（夜晚无尽）** 的波次/逻辑为基础，场景换成蘑菇园背景（IMAGE_BACKGROUND_MUSHROOMGARDEN）。
- **5 条路**（修正了原版蘑菇园背景初始化里没有行类型、导致 6 路出怪的问题）；不会在虚构的第 6 路出怪。alpha2.1.1 核对确认仍为 5 路草坪、无水池（`mPlantRow={1,1,1,1,1,0}`，背景 6）。
- 使用**独立存档** `game1_72.dat`；旗帜数记在自己的条目上，与游戏内显示一致；游戏内标题同样为 `Survival: MushGarden (Endless)`。
- 说明：alpha2.1.1 起蘑菇园背景改用重绘的 **1400×600** 版本；AQE/MGE 按其他无尽场地的标准 1400×600 方式呈现，16:9 下不再有右侧空白。仅主菜单 Zen Garden 的蘑菇园场景从源图第 334 像素开始显示。

**热修（alpha1.2.0 修正）**
- 修正存档文件名里的“用户编号”参数：`0x4568D0`（生成 `userdata\game%d_%d.dat`，第一个 %d 来自 ECX）的跳板原来调用 `FixSaveSeq` 后没有恢复 ECX（被 C 函数覆盖成 `g_moonMode`），导致普通模式的存档被写成 `game0_13.dat`。
- 跳板改为 `push ecx; push edx; … call FixSaveSeq … pop edx; pop ecx`；已验证重新生成的存档名回到 `game1_*.dat`。
- 已把误存的 `game0_13.dat` 重命名回 `game1_13.dat`（Pe 存档）。
**对第一次玩 PvZ 的人有什么帮助**
- 提供第二个“直接可玩”的新场景无尽：同样是 Mini-Games → Limbo 页点开就玩，选卡规则与原版一致，但场地是蘑菇园（夜晚 + 蘑菇主题背景），视觉新鲜、难度与原版夜晚无尽相同。
- 独立存档与独立旗数：新手可以放心探索，不会把 ME/RE/NE 的记录混在一起。
- 两个新无尽（ME、MGE）都放在一个很容易找到的页面里，第一次进游戏的人在熟悉“选卡 → LET'S ROCK → 打僵尸”之后，马上就能换场景继续玩，不用背菜单。

---

## alpha1.2.0 — seq 上限 73 + 添加 AQE（Survival: Aqua (Endless)）

**做了什么**
- 把游戏的挑战表硬上限从 **72 提到 73**（新的第 73 条 = index 72 / seq 73）：
  - 定义表尾指针 `0x6A3260 → 0x6A3278`（8 处循环边界）、构造循环 `0x6A3268 → 0x6A3280`；
  - ChallengeScreen 的按钮指针数组原本内联在 `+0xA0` 且紧贴 `mApp(+0x1C0)`，放不下第 73 个 → 把数组搬到单独的 73 槽数组（析构 / 两处绘制循环 / 更新循环 / 按钮查找全部改指），并把“按 6 条一组的可见性循环”从 12 组扩到 13 组（多出的 5 个不存在记录用哑元按钮承载，避免越界）；
  - 析构 / 绘制循环计数 72→73，ButtonPress 的按钮 id 上限 271→272，旗帜文本序号范围改到 73。
- 第 73 条记录放到 `0x6A3260`（原表后 24 字节未使用区域），内容：
  `{seq=73, unlock=10, page=2, row=2, col=4, name="Survival: Aqua (Endless)"}` —— 正好盖在 Limbo 页原来的 **Tree of Wisdom** 格子上（后创建的按钮在最上层，点击/绘制都优先它）。
- AQE（Survival: Aqua (Endless)）：
  - 点击 seq73 入口 → 以 **DE（Survival: Day (Endless)，seq 11）** 为中性无尽底子启动，场景背景设为 **8（IMAGE_AQUARIUM1，内部 bg=8，即 1-based 的“background9”）**；目标行为是 6 路、第 3/4 路（0-based 行 2/3）为水路；
  - **alpha2.1.1 修复**：原 D6E 背景行跳转钩子在 `0x40a64b` 对背景 8 有 `cmp eax,8; je 0x40a667` 短路，跳过 `0x40a654` 的 `mov ecx,2`（PLANTROW_POOL），导致行 2/3 写入陈旧 ECX、被当作草坪。现在背景 8 走回 `0x40a650`→`0x40a654`→`0x40a667`；并为 AQE（bg=8、GameMode 11）补充 `StageHasPool`/`StageHas6Rows` 判定。修复后 `mPlantRow={1,1,2,2,1,1}`，6 路且第 3、4 路为水。
  - 独立存档 `game1_73.dat`（存档名重映射 11→73）；标题临时借用 DE 记录显示 `Survival: Aqua (Endless)`（离开即还原，不改 DE 的定义）；
  - 旗帜数记到 seq73 的条目上（index 72，紧接 flags 数组末尾的未用区），与游戏内 “N flags completed” 一致；
  - 出怪由 **background9 自动决定**（不再绑定 PE 的波次表）——用户已手动验证符合逻辑。

**热修（alpha1.2.0 修正）**
- 修正存档文件名里的“用户编号”参数：`0x4568D0`（生成 `userdata\game%d_%d.dat`，第一个 %d 来自 ECX）的跳板原来调用 `FixSaveSeq` 后没有恢复 ECX（被 C 函数覆盖成 `g_moonMode`），导致普通模式的存档被写成 `game0_13.dat`。
- 跳板改为 `push ecx; push edx; … call FixSaveSeq … pop edx; pop ecx`；已验证重新生成的存档名回到 `game1_*.dat`。
- 已把误存的 `game0_13.dat` 重命名回 `game1_13.dat`（Pe 存档）。
**对第一次玩 PvZ 的人有什么帮助**
- 新玩家又多了一个可直接点开就玩的“无尽”场景（水族馆风格）：Mini-Games → 第 3 页 → 点 `Survival: Aqua (Endless)` → 选 10 张卡 → LET'S ROCK 即可开始。
- 与 ME、MGE 一样是独立存档与独立旗帜记录，新手随便试不会冲掉原版 RE/NE 等成绩；它同时也是“原版挑战表可以扩展”的第一个例子（上限 72→73）。
## alpha1.2.1 — TEC PAUSE（勾选式高级暂停 / 0.25 倍速）

**新增内容**
- OPTIONS 菜单自定义区最下面新增一行 **TEC PAUSE**（文字样式与其它自定义行一致），右侧是 **游戏原生 Checkbox**（与 Full Screen 同一个控件类 / 同一组勾选图片，勾上显示绿色对勾）。勾选状态保存到注册表 `TecPause`。
- 勾选后实现「超高级暂停」工具的功能，**完全内嵌在 bass.dll 里，不启动也不调用任何外部 exe**：
  - **空格**：暂停开/关（冻结游戏逻辑更新）；
  - **Ctrl**：0.25 倍速开/关（每 4 帧才更新 1 帧）；
  - 仅当关卡（Board）存在时响应，不影响菜单/对话框输入；按键自动重复会被忽略。
- 原理（与那个工具相同，但由我们自己的 DLL 完成）：
  - PvZ 主循环 `0x452650` 会读两个全局标志：`0x6A9EAA`=慢速、`0x6A9EAB`=暂停分支；慢速用计数器 `0x6A9EC4` 每 4 帧放行 1 帧；
  - 原版 `0x6A9EAB` 分支执行 `mov eax,0x14`（20 倍快进）；我们把立即数 `0x4526D3` 改成 0，于是同一分支变成 0 次更新 = 冻结；
  - 空格/Ctrl 在游戏窗口过程里切换 `0x6A9EAB` / `0x6A9EAA` 标志；取消勾选时同时清零两个标志并把立即数恢复为 0x14。
- 实测（读游戏计数 `app+0x838`）：正常 100 次/秒 → 空格后 0 → Ctrl 时 25 → 再恢复 100；`0x4526D3` 在勾选后为 0x00。

**对第一次玩 PvZ 的人有什么帮助**
- 想在关卡里“停一下”看清局势：勾上 TEC PAUSE 后按空格即可冻结，再按一次继续；
- 想慢动作练习布阵/观察出怪：按 Ctrl 变成 0.25 倍速，再按 Ctrl 恢复；
- 无需另开修改器或懂内存工具：一个勾选框全搞定，且不会改动原版选项。
## 新手上手建议（第一次进游戏）

1. **先调手感**：`Options → MOUSE`，滑块到觉得“指哪打哪”为止（数字框可精确输入）。
2. **再调画面**：窗口模式下用 `WIN RATIO` + `PIXEL` 选一个填满屏幕、文字清楚的组合；全屏则直接勾 `Full Screen`。
3. **开始游戏**：主菜单点 `Adventure` 学流程（太阳 → 种向日葵 → 种豌豆 → 守住房子）；或直接点 `Mini-Games` 玩现成关卡。
4. **想玩“无尽”**：先完成 `SURVIVAL` 的5个普通 + 5个 Hard 非无尽模式（共10个奖杯）。达到10/10后，`SURVIVAL` 页第3行是官方无尽 DE/NE/PE/FE/RE，第4行是 ME/AQE/MGE/ZGE/Advanced；`Mini-Games` → 第3页（`Limbo Page`）第3行末两格的 `Survival Day-6Rows (Endless)`（D6E，六行白天）与 `Survival Night-6Rows (Endless)`（N6E，六行夜晚）、第4行第1列的 `Survival: Roof-6Rows (Endless)`（R6E，六行屋顶）、第4行第2列的 `Survival: Moon-6Rows (Endless)`（M6E，夜晚屋顶六行）、第4行第3列的 `Survival: Flood (Endless)`（FLE，洪水无尽；PE base13、五水一陆、用户底图）、第4行第4列的 `Survival: Pool-Reversed (Endless)`（PRE，水陆反转无尽；PE base13、4水2陆、用户底图；卡面短标签 `Pool-Reversed` / `(Endless)`）、第4行第5列的 `Mush Garden-6Rows (Endless)`（MG6E，六行蘑菇园无尽；MGE base12、六行草坪、用户底图；卡面 `Mush Garden-` / `6Rows (Endless)`）以及全部小游戏也一起解锁。之后选10张植物卡并点 `LET\'S ROCK!` 即可开始（AQE/MGE/D6E/N6E/R6E/M6E/FLE/PRE/MG6E 仍按各自规则运行）。未满10/10时卡片显示 `?`，不可进入。
5. **想管理自由存档/六行场地**：同样在完成10个非无尽 Survival 奖杯后，`SURVIVAL` 页第4行第5列的 `Advanced...` 才会解除挂锁并打开5077无尽自由存档管理器；新建存档时可选择17个背景，包含 `Day-6Rows` / `Night-6Rows` / `Roof-6Rows` / `Moon-6Rows` / `Flood` / `Pool-Reversed` / `Mush Garden-6Rows`。也可以直接从 `Limbo Page` 第3行第4/5列的 D6E/N6E 入口、第4行第1列的 R6E 入口、第4行第2列的 M6E 入口、第4行第3列的 FLE 入口、第4行第4列的 PRE 入口或第4行第5列的 MG6E 入口进入对应场地。未满10/10时这些入口显示 `?`、不可进入。管理器选择 Roof-6Rows / Moon-6Rows / Flood / Pool-Reversed / Mush Garden-6Rows 创建的存档写入 `userdata\endless`，不会写入直接存档的 `game<user>_78.dat` / `_79.dat` / `_80.dat` / `_81.dat` / `_82.dat`。alpha2.1.3.5 的 `bass.dll` + `main_el.pak`（含 R6E/M6E/FLE/PRE/MG6E 背景）与已打补丁的 exe 已包含这些功能。
6. **想找隐藏小游戏 Squirrel**：`Mini-Games` → 第 3 页（`Limbo Page`）第 2 行第 3 列原本是 Zen Garden，现在是 `Squirrel`；它同样需要先拿到 10/10 生存奖杯解锁。进入后用铲子挖开满场 Wall-nuts 找 7 只松鼠；原版最终版没有松鼠精灵，所以松鼠移动时不可见。

## 已知边界

- **Create 页 17 项背景与扩展行**：背景网格为 3 列 6 行；`Pool-Reversed` 在第6行第1列，`Mush Garden-6Rows` 在第6行第2列，`Roof-6Rows` / `Moon-6Rows` / `Flood` 在第5行；Init Grave/Fogable 由5077数据表自动排在完整网格下一行，不是写死坐标。以后再加背景需同时扩大 `kSbBgKeys[17]` / `g_sbBgSel[17]` / `SbGridCount(0)=17` 及相关循环，保持扩展行由网格高度推进。
- **管理器 R6E/M6E 是自由存档变体**：沿用 5077 base seq13，游戏内底部标题为通用 `Survival: Endless`；直接 Limbo R6E/M6E 才显示各自专属标题并使用 base15。管理器存档在 `userdata\endless`，直接模式在 `game<user>_78.dat` / `_79.dat`，不要合并两者。
- **管理器 MG6E**：base seq13 + `g_moonMode=11`，管理器底部标题为精确 `Mush Garden-6Rows (Endless)`；raw16→mode11+background6，读档按 bg6 + 六行全 NORMAL 恢复；存档在 `userdata\endless`，直接模式在 `game<user>_82.dat`，不要合并两者。
- **管理器存档写入时机**：点 Create 只是设定新存档路径并进入新局；`.dat` 由游戏实际保存/退出时写出，不是点击瞬间必然出现。本次验证中 PREUI.dat / FLEui.dat / 56.dat / M6eui.dat / MG6Eui.dat / MG6Emower.dat 均在该路径保存。
- **读档探测保护**：`g_esLoadProbe` 在管理器读档开始前置位、模式检测/恢复完成后清零，期间禁止 stock-RE 第六行清理；不要删除或绕过。
- **管理器模态生命周期**：沿用 alpha2.1.3.2 的原生 `WaitForResult`/`SetResult` 时序，本版没有加入启动延迟。试验过在当前 1001 结果后改用 120ms 定时器启动，会导致读档在定时器触发前停在 ntdll、窗口无响应；已回退。不要修改这一生命周期而不复查。
- **Survival 5×4 布局与底部按钮**：page0 现在有完整 4 行，第 4 行卡片命中区覆盖 `Back to Menu` 按钮上半部；实测点击按钮下半部（canvas 约 y=570）可返回主菜单。未修改按钮优先级。
- **9/10 挂锁显示**：page0 原生只画 `mChallengeRecords[index]==0` 的大挂锁；9/10 时已有旗数的 page0 禁用卡（NE/FE/RE、ME/AQE/MGE，以及原 PE）显示 `?`+旗数而不显示大挂锁；DE/ZGE/Advanced 等记录为0的卡显示 `?`+原生挂锁。page2 仍走强制挂锁 hook；R6E、M6E、FLE、PRE 与 MG6E 的 9/10 锁定和点击无效均已在 user4 验证。page0 本次未重复锁定点击。
- **D6E/N6E 位置与缩略图**：位于 Limbo Page row2 col3/col4（原 MGE/AQE 位置），使用该页默认 frame/花瓶缩略图；名称/标签、存档名与 seq 映射仍正确。
- **D6E/N6E 规则**：base seq13 + 背景 10（Day-6Rows）/ 11（Night-6Rows），六行 `rows=1,1,1,1,1,1`；没有独立波次表。存档 `game<user>_76.dat` / `_77.dat`，旗帜记录索引 75/76。
- **R6E 规则**：record 77 / seq 78，`g_moonMode=7`，base seq15（Roof Endless），背景4，六行；存档 `game<user>_78.dat`，flags/seq 78。没有独立波次表；不能复用 RE 的 record 或改用背景5。R6E 缩略图为 Limbo Page 默认 frame10。
- **M6E 规则**：record 78 / seq 79，`g_moonMode=8`，base seq15 + 背景5（与 ME 同源的 Roof Endless 波次和夜晚规则），六行；存档 `game<user>_79.dat`，flags 索引 78。M6E 使用独立的 record/seq/模式/存档/标题/背景图像，不占用或修改 ME 的 record70/mode1/存档/背景5 stock 路径。
- **M6E 背景**：使用新 `main_el.pak` 中的 `IMAGE_M6E_BACKGROUND`（`images\M6E_background.jpg`）；`Board::DrawBackdrop` 的背景5分支仅在 mode8 选择它，ME mode1 和其余模式仍使用 stock `IMAGE_BACKGROUND6BOSS`。旧 2.1.3.0 的 `main_el.pak` 没有该资源，不能混用。
- **M6E 隔离与残留行**：ME 的 path/背景/记录未改；为遵守“不修改 ME”的要求，没有添加会改变背景5/ME行为的第六行清理。用 PvZ Tools 将 M6E 的已保存 Board 原地切换显示为 ME 时，row5 可能保留 M6E 内容；这与 R6E 对背景4提供的 `RoofRowFixOnGameThread` 不同。
- **FLE 规则**：record 79 / seq 80，`g_moonMode=9`，base seq13 + stock Pool 背景2（沿用 PE 的出怪/昼夜规则）；当前挑战表总上限82（MG6E 已扩到 seq82），`MapUnlockIndex` 覆盖 70..81 并将 FLE record79 映射到 PE record12；直接存档 `game<user>_80.dat`、旗帜索引79；标题 `Survival: Flood (Endless)`。
- **FLE 行型与底图**：mode9 下 rows 0–4 水路（2）+ row5 草地（1）；`IMAGE_FLE_BACKGROUND`/`images\FLE_background.jpg` 只在 mode9 的 background2 分支替换。alpha2.1.3.6 起，mode9 使用一张连续的 stock `PoolEffectDraw` 网格纵向拉伸覆盖五路水域（y=108..513：临时 IMAGE_POOL 高159→405、焦散 y常量 30/288→76.415/301.925、clip 高600→700、mTransY=-171，绘制后立即还原），原有 `PoolSparkly` 星光和 row5 草地保留。PE mode0 的 stock 图像、行型和池水覆盖保持原样。直接 FLE 在 `game1_13.dat` 存在时不会读取 PE 存档。
- **FLE 管理器与标题**：Advanced Create 页17项含 `Flood`（第5行第3列）；raw14 → mode9 + 背景2，存档仍在 `userdata\endless`；读档按 bg2 + FLE 行型恢复。管理器 FLE 自由存档标题为 `Survival: Flood (Endless)`，R6E/M6E 管理器存档仍为通用 `Survival: Endless`，MG6E 为专属 `Mush Garden-6Rows (Endless)`。
- **资源包升级/回退**：当前 alpha2.1.3.6 沿用 alpha2.1.3.5 的 `main_el.pak`（`95E211BD…`，28,763,337 字节，2,420 条目，含 PRE 与 MG6E 图片）；本次只替换 `bass.dll`、不改 pack/exe。初始 PRE-only alpha2.1.3.5 的包为 `46CB2DCE…`（2,419 条目），alpha2.1.3.4 的包为 `8388F435…`（2,418 条目），均不可与当前 DLL 混用。
- **FLE/PRE/MG6E 验证边界**：FLE 水面波纹修复在 work2（alpha2.1.3.5 工作构建）上验证：同存档两帧、PRE 回归正常、运行时临时参数已还原。此前的 FLE/PRE/MG6E 直接与管理器、光效搬移、PE 隔离、user4 10/10-9/10 锁测验证记录保留。最终 alpha2.1.3.6 只将版本串改为 alpha2.1.3.6 后重编译；当前安装为 alpha2.1.3.6（DLL `65DCF751…`、pack `95E211BD…`）。未单独执行完整打一旗后的 FLE/PRE/MG6E 旗数写入测试。
- **PRE 规则**：record80 / seq81，`g_moonMode=10`，PE base seq13 + stock Pool 背景2（沿用 PE 的出怪/昼夜规则）；当前挑战表总上限82，`ButtonPress`/flags 标签范围到 `0x51`，`MapUnlockIndex` 覆盖 70..81 并将 record80 映射到 PE record12；直接存档 `game<user>_81.dat`、旗帜索引80；标题 `Survival: Pool-Reversed (Endless)`。挑战表记录区：PRE 在 `0x6A3320`、MG6E 在 `0x6A3338`，表尾到 `0x6A3350`、构造循环尾到 `0x6A3358`；`gArtChallengeSunFlower` 已迁到堆副本。
- **MG6E 规则**：record81 / seq82，`g_moonMode=11`，MGE base seq12 + background6，六行 `{1,1,1,1,1,1}`；初始允许僵尸 `[0,2,4,19]` 与 MGE 一致；直接存档 `game<user>_82.dat`、旗帜索引81；标题 `Mush Garden-6Rows (Endless)`。挑战表上限82；`MapUnlockIndex` 把 record81 映射到 PE record12；`FixSaveSeq`/`FixFlagsSeq` mode11+seq12/13→82。
- **MG6E 背景与 MGE 隔离**：`IMAGE_MG6E_BACKGROUND`/`images\MG6E_background.jpg` 只在 mode11+background6 选择；MGE mode2 仍是 stock 蓝/橙图、5 行、row5=DIRT、`[0,2,4,19]` 出怪。六行仅对 MG6E 开启，不能把 MGE 改成六行或复用其标题/背景。
- **Art Challenge Sunflower 数组**：MG6E record81 占用原 `0x6A3338` 的 `gArtChallengeSunFlower` 起始 24 字节；启动时已把完整 216 字节数组复制到堆并重定向 `0x424A1C`、`0x424CFF`、`0x424E57` 三处引用。Art Challenge Sunflower 已验证可进入 `appmode=40`。
- **MG6E 管理器与标题**：Advanced Create 第17项 `Mush Garden-6Rows`（第6行第2列）；raw16→mode11+background6；读档按 bg6 + 六行全 NORMAL 恢复；管理器标题为精确 `Mush Garden-6Rows (Endless)`。普通 Mushroom/MGE 的 background6 不走 mode11，row5 为 DIRT；不会误判。
- **PRE 行型、底图与光效**：mode10 下 rows `{2,2,1,1,2,2}`（0,1,4,5水路；2,3陆路）；`IMAGE_PRE_BACKGROUND`/`images\PRE_background.png` 只在 mode10 的 background2 分支替换。`PoolEffectDraw` 在 mode10 偏移 -163/+160 绘制上下水面；PoolSparkly 在 mode10 由 `(450,295)` 改为 `(450,132)` 与 `(450,455)` 两套，返回上方系统；中间陆路的移动光点被移除，底图烘焙的静态白花保留。
- **PRE 管理器与标题**：Advanced Create 页17项含 `Pool-Reversed`（第6行第1列）与 `Mush Garden-6Rows`（第6行第2列）；raw15 → mode10 + 背景2，存档仍在 `userdata\endless`；读档按 bg2 + PRE 行型恢复 mode10。管理器 PRE 自由存档标题为 `Survival: Pool-Reversed (Endless)`。FLE/Flood 与 R6E/M6E 既有管理器行为保持。
- **PRE 与 PE/FLE 隔离**：PRE 与 PE 共用 base13/背景2，但 mode10 才替换 PRE 图、反行型、水面偏移与闪光位置；PE mode0 的 stock Pool 图像/行型/池水覆盖保持。FLE mode9 的图像/行型和 2.1.3.6 纵向拉伸水面保持；PRE 不得改动 FLE record79/seq80/`game<user>_80.dat`。`game1_13.dat` 与 FLE/PRE 直接存档在受控测试中未互写。
- **PRE 卡面标题**：卡面因 stock 两行牌匾无法容纳全称使用 `Pool-Reversed` / `(Endless)`；游戏内/加载标题仍是 `Survival: Pool-Reversed (Endless)`。不得重新引入会触发 nvd3dum 崩溃的运行时字体复制/缩放。
- **六行几何**：R6E 的六行屋顶钩子对 `(mode7+背景4)` 和 `(mode8+背景5)` 生效；行距 71 px、列距 80 px、每列 eaves 顶决定屋顶斜坡，列3/4 上移 8/6 px。MG6E（mode11+background6）在 `PixelToGridY`/`GridToPixelY` 的六行比较分支中额外打开六行草坪路径（`Bg6InstallCmpMode11Bg6`），不进入屋顶 eave 几何；MGE mode2 保持 5 行。`GridToPixelY` 返回 `cellTop-31`，`PixelToGridY` 鼠标/种植用可视行带，Starfruit/Cattail 用按调用返回地址选择的弹射物行带；不要改成简单互逆。`g_r6eEaveTops={534,514,498,480,460,444,442,441,442}`。
- **RE 第六行清理**：只针对背景4；将 row5 设为 DIRT 并对行5存活 Plant 调 `Plant::Die`；不清除 row5 zombie/mower。R6E 内恢复 row5 NORMAL。若把 R6E 的已保存 Board 原地切显示为 RE，需保留该清理。
- **小推车**：R6E/M6E/MG6E 均只在绘制副本上移 8 game px；MG6E 仅在 mode11+background6 进入该分支（work3），真实 `mPosY`、`mRow`、50×80 攻击矩形和判定未改。不要用修改真实对象位置的方式实现视觉上移。ME 和 MGE 使用原绘制不变。
- **PvZ Tools 全场种植**：PvZ Tools 2.6.0 的“行=0、列=0”全场操作按原版屋顶 5 行范围遍历，会漏掉 R6E/M6E 第 6 行；把行单独设为 6 可种第六行。这是外部修改器限制，本版未修改修改器。
- **Cattail 屋顶**：正常屋顶场景不允许种 Cattail；验证中的屋顶 Cattail 是用 PvZ Tools 强制放置，仅用于弹丸行归属测试，未改种植规则。
- **Art Challenge Wall-nut**：挑战表扩容占用原版种子数组后，本 mod 使用 216 字节私有副本并重定向 3 处基址；继续有效。
- **Squirrel**：原版最终版无松鼠精灵，松鼠移动不可见；只开放原版入口。
- **page0 奖杯计数**：page0 调用 `0x455ba0` 时只统计 stock 10 个非无尽 Survival（seq1..5 ≥5 旗、seq6..10 ≥10 旗）；R6E/M6E/FLE/PRE/MG6E/ME/AQE/MGE 等自定义模式旗数不计入顶部奖杯数。
- **入口锁定范围**：`MapUnlockIndex` 覆盖 records 10/11/13/14、35..49、70..81，映射到 PE record12（10/10）；records 70..81 包含 ME、MGE、AQE、ZGE、Advanced、D6E/N6E、R6E、M6E、FLE、PRE、MG6E。page0 前两行经典 Survival 保持原版条件，PAGE 1/3 保持原版解锁。
- **卡片标题与分行**：page0 enabled 标签按 ≤22 / 23..25 / >25 三档处理；D6E/N6E 卡面 `Survival Day-` / `6Rows (Endless)`、`Survival Night-` / `6Rows (Endless)`；R6E 卡面 `Survival: Roof-` / `6Rows (Endless)`；M6E 卡面 `Survival: Moon-` / `6Rows (Endless)`；MG6E 卡面 `Mush Garden-` / `6Rows (Endless)`（游戏内标题完整 `Mush Garden-6Rows (Endless)`）；FLE 卡面 `Survival: Flood` / `(Endless)`；PRE 卡面因 stock 两行牌匾宽度限制使用短标签 `Pool-Reversed` / `(Endless)`（游戏内标题仍为 `Survival: Pool-Reversed (Endless)`）。官方长标题与 ME/AQE 在括号前分行。禁止在运行时复制/缩放 ImageFont 挤标题。
- **背景呈现边界**：AQE/MGE 与温室（主菜单 Zen Garden、ZGE）为标准 1400×600 呈现（x=-220）；仅主菜单 Zen Garden 的 Aquarium / Mushroom Garden 固定从源图第 334 像素开始（x=-333）。可见宽度按窗口宽高比变化。
- **ZGE 规则**：以 Day Endless（GameMode 11）为底，背景 7、5 路草坪、无水池/屋顶/夜晚/墓地；出怪由原版 survival 生成器按背景 7 属性筛选。未实现独立波次表或 4×8 禅境花园特殊场地。
- **用户存档与验证环境**：FLE 水面修复使用管理器测试档 `FLErip.dat`（`FLEui.dat` 的副本）、原 `FLEui.dat` 与 PRE 回归副本；未修改/删除用户已有直接/自由存档。MG6E 入口/锁测/小推车历史使用 user1（111）与 user4（临时9/10后恢复10/10），`CurUser` 为 REG_SZ `"111"`；`MG6Eui.dat`/`game1_82.dat` 等用户文件未在本次水面测试中被覆盖。不要自动恢复/覆盖玩家存档。冻结前快照 `backup\pre-alpha2.1.3.6-20261220-193023` 仅作备份。
- **最终安装核对**：游戏根 `bass.dll` 与 `main_el.pak` 已核对为与稳定技能一致（`65DCF751…` / `95E211BD…`）；alpha2.1.3.6 启动日志出现 `LeafVZ alpha2.1.3.6 worker start`（最终启动验证见 `verification-alpha2.1.3.6.log`）。冻结期间未自动恢复/覆盖玩家存档；PvZ Tools 2.6.0 未被关闭。
- `main_el.pak` 不含 `properties/partner.*`；这些保留在 `properties`。

## 文件清单（插件）

| 文件 | 说明 |
|---|---|
| `bass.dll` | LeafVZ 主体（alpha2.1.3.6，SHA256 `65DCF751...`，1,804,213字节，启动时由 exe 加载） |
| `main_el.pak` | alpha2.1.3.6 当前资源包（沿用 alpha2.1.3.5，SHA256 `95E211BD...`，28,763,337字节，2,420条目；原版6b基础资源 + 5077六行背景 + 重绘1400×600 Aquarium/Mushroom Garden/温室背景 + R6E背景 `images\R6E_background.png` + M6E背景 `images\M6E_background.jpg` + FLE背景 `images\FLE_background.jpg` + PRE背景 `images\PRE_background.png` + MG6E背景 `images\MG6E_background.jpg`）；游戏实际读取它 |
| `PlantsVsZombies.exe` | 含自 alpha2.1.0 起的12字节 `main.pak`→`main_el.pak` 文件名补丁（alpha2.1.3.6未变；补丁后 SHA256 `C8F7D869...`） |
| `PlantsVsZombies.exe.original` | 原版 exe 备份（回退/重新打补丁用） |
| `main.pak.bak` | 原版 `main.pak` 备份（回退到 alpha2.0.0.1/原版用） |
| `bass_original.dll` | 原版 bass.dll 备份（音频用，必须保留，勿删） |
| `properties/` | partner.xml / partner.xml.sig / partner_logo.jpg；alpha2.1.3.6 不需要 loose `resources.xml` / `LawnStrings.txt` |
| `卸载-恢复原版.bat` | 旧版一键卸载脚本；alpha2.1.3.6 请按 `pvz-mod-nativescreen-stable\ROLLBACK.md` 回退（同时恢复 exe 与 main.pak） |
| `mod_source/` | 源码（C++ / 汇编 stub / 构建脚本、字库贴图）与阶段快照；完整稳定归档见 DSH 技能 `pvz-mod-alpha2-1-3-6-stable` |
