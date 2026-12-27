# LeafVZ 5077 无尽自由存档 UI 复刻 —— 交接文档（UI 优先版，2026-12-19）

> **总规则**：迁移/复刻别的项目的功能时 **UI 优先** —— 先按目标项目原版方式完整复刻 UI
> （窗口类/虚表/游戏字体绘制/数据表/长页滚动/控件反馈/输入命中），再在这套 UI 上接功能。
> **禁止**“先做能跑的功能、UI 之后再说”，**禁止**按现有功能调整或简化 UI 布局。
> 唯一例外：目标 UI 奇丑无比。详见工作区根 `AGENTS.md`。
> 本项目的“目标原版”= **5077 Endless Edition**（源码 `%USERPROFILE%\Downloads\源代码.CT`，exe 见下）。
> 下文的“现状”仅用于说明哪些基础设施已通、哪些是**必须被替换的临时自绘实现**，不代表可以按现状定 UI。

## 1. 目标与依据

- 目标：把 LeafVZ 的 `Advanced...`（Survival 页 page0,row2,col3，seq74）打开的“无尽自由存档”管理器，
  做成与 5077 Endless Edition 的 UI **完全一致**：外观、布局、字体、按钮/勾选反馈、长页滚动、命中逻辑、
  以及 5077 的数据表/绘制管线；UI 对齐后才把加载/创建等行为接到 5077 的按钮回调上。
- 5077 源码：`%USERPROFILE%\Downloads\源代码.CT`（3343 行 Auto Assembler；数字不带 `#` 为十六进制）
- 5077 exe：`D:\Program Files (x86)\5077_Plants_Vs_Zombies_Endless_Edition_Ver2.3\5077_Plants_Vs_Zombies_Endless_Edition_Ver2.3\PlantsVsZombies.exe`
- 游戏目录：`D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN`
- 构建目录：`%USERPROFILE%\AppData\Local\Temp\pvz_sens_build\src`（`pvzopt.cpp`、`hookstub.S`、`bass.def`、`embedded\`）
- 当前部署 `bass.dll` SHA256 `DD2B1FB03DF6DA4AA751E6A240B8EFDCD783D06DA78ABDEB8543029CE8A40F33`；回退 skill `pvz-mod-nativescreen-stable`（`refs\bass.dll` = `693526B5F832B47CCFA07B8F975D0824E1365068C6E9C14F2C2C573E75F71491`）。
- 构建：
  - `g++ -c -O2 -std=c++17 pvzopt.cpp -o pvzopt.o`
  - `gcc -c hookstub.S -o hookstub.o`
  - `g++ -shared -o bass.dll pvzopt.o hookstub.o bass.def -lgdiplus -luser32 -lgdi32 -ldxguid -lddraw -static -static-libgcc -static -static-libstdc++`
  - msys PATH：`$env:PATH="$b\msys\mingw32\bin;$env:PATH"`；测试脚本 `%TEMP%\pvz_sens_build\test\pvz.ps1`（`Click-Canvas`/`Snap-Top`，截图在 `shots\`）。

## 2. 5077 的 UI 实现方式（必须照这个来）

### 2.1 原生 Screen（基础设施已接通）

5077 在 `Endless_Next`（exe 0x7941E4，挂在 0x42F7A0）为 PE 格创建自己的 Screen：`New_SelectBoard(app)`（0x7941FE）。
我们已把同样的创建/注册流程接到 `ModeNote(seq=74)` → `SbOpenScreen()`（入口仍是用户规定的 `Advanced...`，不截 PE）：

1. `app[0x134](0x64)`（0x451800）
2. `screen = app[0x64](0x64, 1, 0x6A533C×4)`（0x451580：分配 0x16C 字节 Screen；`app` vtable +0x64）
3. `*(void**)screen = SbVtable`（5077 exe 0x7944CE 的 84 项整表；真实槽位 **0x58 Update / 0x68 Draw / 0xDC MouseUp / 0xEC MouseWheel** 换成我们的 thunk）
4. `screen+0xC=0xC; +0x16C=0（滚动偏移）; +0x170=0（文件数）; +0x174=0（页: 0=读取页, 1=创建页）`
5. `screen` 虚表 `+0x9C`（0x539BD0）参数 `(0,0,800,600)`
6. `app[0x12C](0x64, screen)`（0x546320；内部先调用 `app+0x134(参数)`）
7. `WidgetManager(app+0x320, vt 0x66F8B4)[0x20](screen)`（0x538D90），之前先保存原 focus（`wm+0x88`）
- 不要调用 `screen` 虚表 `+0x12C`（0x540FB0；模态等待，会阻塞）。
- `SbVtable` 与 thunk 在 `pvzopt.cpp`/`hookstub.S`；thunk 把 thiscall 转 cdecl（`ret 4/16/4`）。
- 框架调用实测：`Draw` 参数为 `Graphics*`（vt 0x67254C）；`Graphics*+4` 不是 DDraw surface；当前绘制在 present 钩子里（BltHook 的 src 表面 GetDC→`EsDraw`），**这是替换前的临时方案**。

### 2.2 数据表与长页滚动（UI 核心，尚未移植）

- **List 页**（`screen+0x174==0`）：FindFirstFile `userdata\endless\*.dat` 计数（`[esp+60]` 中 cFileName 判定只读用于 Lock），
  每页 10 行、行距 0x43、起始 y=0x37；行内按钮 x=0x1A2(Load)/0x195? 以窗口坐标为准（源码 0x280=640? 见下），
  实际常量：`280/405/530/655`（十进制? 注意 CT 无 `#` 为十六进制 → 0x280 等需再核对），
  行按钮矩形 `Point_IfInButtonRect(x, y, 117x42 之类)`；
  bottom `CREATE A NEW SAVE...`（x 226..574、y=0x64+scroll）与 `CLOSE`（x 700..789、y 570..596）；
- **Create 页**（`screen+0x174==1`）是**一张长页 + 滚动条**：
  - 表 `Window_SelectBoard_Draw_Create_List`（CT 1099 起），每条 **0x1C 字节**：`{类型, 数据/文本, 状态或回调指针, [C], [10], [14], [18]}`，以 `-1` 结束；
  - 类型：**0=文本、1=勾选、2=网格、3=文本框、4=按钮**；
  - 顺序：`Save Name:` 文本 → `Use Mode I/II/EndlessSet` 按钮 → `Set Background:` 文本 → 背景网格（12 项、3 列，`List`：`ELSELECT_S_1..S_9,GROUND1..3`，状态字节为各表内 `Set1..SP` 初值）→ `Init Grave`、`Fogable` 勾选（状态字节 `..._SetGrave/..._SetFog`，`[18]=If0/If1` 回调）→ `SetFlags:` 文本 → 文本框 → `LawnMowers/Rake/Unlimited Sun/Drop Gold` 勾选（`If2`）→ `Define Sun:` 文本 → 文本框 → `Zombie List:` 文本 + 说明 → 僵尸网格（`List2`；CT 版 `dd 21 3` 21 项×3 列，**目标 exe/截图是 33 项 3 列**，以 exe 为准）→ `Create` 按钮 → `-1`；
  - 滚动：`screen+0x16C` 为偏移，`Window_SelectBoard_Update`（exe 0x79461E 附近）用滚轮、上下方向键（`widgetmgr+0xF4+0x26/0x28`）改它，`->`绘制时按偏移裁剪（`Draw` 里对每项 y 减 offset）；`Window_SelectBoard_MouseUp`（0x795B64）按偏移命中同一表；
  - 控件布局推进由每条记录的 `[10]`（x 前进）、`[14]`（y 换行）标志与上一项宽高决定（`Update` 里 `if [esi+18] callback 返回真` 才显示；`x=30` 为初始左边界、`y=100-offset` 初始）；
  - 状态字节初值即表内数据（如 `Set1` 等处的 dd 1/0），不要自造状态变量；
  - 文案：`ShowTextB`（见 2.3），文本是 `[ELSELECT_*]` key，由 `0x5195D0` 取本地化文本（LawnStrings 里有全部标签，可在游戏 `C:\...\mod_source` 或 5077 的 `properties\LawnStrings.txt` 查）。
- 现在代码里的 `g_esState=10/11` 两页拆分、自绘的 Create/僵尸页、自造按钮反馈都是**临时占位，必须删除**，改为上述单页长表 + 滚动。

### 2.3 绘制管线（必须用游戏 Graphics）

- **ShowTextA / ShowTextB**：5077 的文本绘制函数。已按字节搬入 DLL：
  - `ShowTextA` @0x794031（`ret 0x28`，10 参数），`ShowTextB` @0x794165（`ret 0x2C`，11 参数）；
  - 区间 0x794031–0x7941E3，435 字节 → `src\embedded\showtext.bin` → `hookstub.S` 的 `_g_showTextBlob`；
  - 0x794000 不可分配 → 运行时 `VirtualAlloc(NULL)` + 对 10 个 rel32 调用点重定位（相对 0x794031：`0x22,0x85,0xA2,0xDE,0xFB,0x107,0x125,0x177,0x19D,0x1A4`）；
  - 调用点：0x404450×2（String ctor）、0x586CC0、0x58DF70（量字）、0x587120（画字，Graphics 可能在 EAX，__usercall）、0x404420×3（String dtor）、0x5195D0（取字符串，结果 SSO：`+4` 指针 / `+0x18` 长度）、0x794031（ShowTextA 自调）。
  - 目前 **调用参数未对上**：按 `Draw_Button` 的压栈顺序试 `ShowTextB(g,x,y,"ENDLESS",255,255,255,255,*(void**)0x6A74B0,1,0)` 崩溃 → 已禁用，初始化代码留在 `SbDrawC` 开头。**必须先把 ShowTextA/B 参数核对通，才能做 UI 文案。**
- **按钮绘制** `Window_SelectBoard_Draw_Button`（CT 1582）：
  - 正常图 `[0x6A79CC]`、禁用图 `[0x6A76FC]`、悬停高亮 `[0x6A77E0]`；用 `0x512950`（Graphics 在 ECX；栈 (x,y,?,1.0)；缩放 `[0x679528]`）；
  - 悬停判定：`manager+0xE0/E4` 减去 `screen+0x30/34` 落在按钮矩形内；命中用 `Point_IfInButtonRect`；
  - 文字走 `ShowTextB`（字体 `[0x6A74B0]`，颜色 0xFF/0x7F，偏移 x+0x58/y+0x30）；
  - 我们现在用自绘描边（`EsHl`）作悬停反馈，**必须换成上述图像高亮**。
- 鼠标命中逻辑（`Window_SelectBoard_MouseUp`/`Update` 的 `Point_IfInButtonRect`）应照 5077 移植；当前是自写的 `EsClick`/`g_esState` 状态机，属于**临时输入逻辑**。

### 2.4 输入

- 目前：`HookWndProc` 在 `g_esOpen` 时拦截全部鼠标消息并 `EsClick`；键盘（WM_KEYDOWN 含 IME `VK_PROCESSKEY` 处理和 WM_CHAR）也在 WndProc。**WM_MOUSEWHEEL 未拦截**，交给游戏→框架→`Screen::MouseWheel`。
- 最终目标：点击/滚轮用 5077 的 `Screen::Update/MouseUp/MouseWheel` 虚函数 + manager 鼠标坐标（`manager+0xE0/E4 - screen+0x30/34`），`MouseUp` 命中走 5077 的按钮表；键盘输入按 5077 的文本框逻辑（`0x451180` 等，CT 2014 行附近）处理。
- 现有 thunk：`SbUpdateThunk / SbDrawThunk / SbMouseUpThunk / SbMouseWheelThunk`（hookstub.S）；`SbMouseUpC` 里已有 manager 坐标读取（但当前被 WndProc 拦截，走不到）。

## 3. 当前必改项（按 UI 优先排序）

1. **ShowTextA/B 参数**：逐条跟踪其栈（`[esp+...]`）与调用者的压栈，先把最小调用跑通（只画一行已知文本）；
2. **Create 页长表 + 滚动**：按 CT `Window_SelectBoard_Draw_Create_List` 移植（含 0x1C 记录语义、`[10]/[14]` 推进、`[18]` 显隐回调、`List`/`List2` 网格、33 僵尸以 exe 为准），`screen+0x16C` 偏移 + 滚轮/方向键/滚动条；删除现有 `g_esState=10/11` 两页与僵尸独立页；
3. **List 页**：按 CT 的读取页（10 行/滚动/4 行内按钮/`CREATE A NEW SAVE...`/`CLOSE`）重做，替换当前自绘列表；
4. **按钮图与悬停**：按 5077 `Draw_Button` 用游戏贴图 + ShowTextB；替换自绘描边；
5. **命中/输入**：按 5077 的 `Point_IfInButtonRect` 与 `Update/MouseUp` 逻辑接管；WndProc 仅作最终兜底；
6. **UI 全部对齐后**再在对应按钮回调里接我们的行为：Load（`0x44FD00` + `StartChallenge(13,1)` 或 `(13,0)`+字段）、Create（字段写 Board+0x54D4/0x5774/5/6/sun/flags）、Lock（`SetFileAttributesA`）、Rename/Delete（`MoveFileA`/`DeleteFileA`）、Close/返回上一屏；**不得为了这些行为改 UI 布局**。

## 4. 已知问题 / 坑（与 UI 相关）

- **Close 行为**：5077 的 CLOSE 是结束自己的 Screen（modal 结果 1000），回到打开它之前的 ChallengeScreen；
  我们现在 `EsDismiss()` = `g_esOpen=0` + `ReturnToMainMenu(0x44FEB0)` + `wm[0x20](NULL)`：
  - 用户反馈：Close 回主菜单后主菜单点击无响应（加清 focus 后未确认；后续要按 5077 改回 ChallengeScreen）；
  - 试过 `app[0x134](0x64)` + 恢复 `g_sbOldFocus`：自动化点 Close 后管理器画面仍在（失败，已回退）。**下一步应确认 `app[0x12C]` 语义与恢复屏幕的正确 API，再实现 5077 的关闭路径。**
- **点击后画面刷新**：不要在 `Screen::Draw` 里用 `g_presentSrc` 缓存表面画（双缓冲下画面要等最小化才更新）；当前退回在 BltHook 的 src 表面画可用，**但要替换成 5077 的 Graphics 绘制**。
- **Create 页慢**：present 钩子每帧 GDI+ 全量重画（文字大量 DrawImage）。换成 5077 的 `Graphics` 字/图绘制或页面缓存后应解决；**不要为了性能改 UI 结构**。
- **双向信息**：CT 的 `//` 注释里的偏移有时与实际（exe）不符；**虚表/函数地址/槽位以 exe 反汇编为准**（我们已实测槽位：0x58/0x68/0xDC/0xEC）。
- **HookWndProc** 目前拦截所有鼠标消息（`return 0`）；`WM_MOUSEWHEEL` 未拦截；改用 5077 输入后要撤掉这些拦截。
- 不要动 alpha1.2.x 冻结基线（`pvz-mod-alpha1.2.1-stable` / `pvz-embedded-ui-mod`）；回退用 `pvz-mod-nativescreen-stable`。

## 5. 测试与坐标

- 入口路径：启动 → `CLICK TO START`(410,560) → `SURVIVAL`(547,377) → `Advanced...`(555,472，page0 row2 col3)；
- 管理器内设计坐标：List 页 Create 按钮 (418,547)、Close (755,547)；
- 截图/日志：`bass_mod.log` 有 `sb: native screen ... created`、`sb: update self=..`、`sb: draw self=.. arg=.. argvt=..`、`sb: mouseup ..`、`showtext: alloc/relocated`、`blt dst -> ..`；
- 窗口 16:9 时 `Click-Canvas` 用 `clientH/600` 缩放；鼠标命中以画布坐标准（`HookWndProc` 里 `CanvasBox` 换算）。
