# LeafVZ 单 pak 化：main_el.pak

> 2026-12-19 后续：本打包阶段已冻结为 **alpha2.1.0**。最终 DLL 版本为 `alpha2.1.0`，SHA256 `88C48E05E3BA9E39BB2E7757E2B7B30B0D60C883BACFAD4DCB11F02D4AA1AB52`（与 08BB 仅差版本字符串）；`main_el.pak` 与 exe 补丁与本文件一致。当前稳定技能为 `pvz-mod-alpha2-1-0-stable`（DSH kebab-case；上一版入口 `pvz-mod-alpha2-0-0-1-stable`，总回退见 `pvz-mod-nativescreen-stable\ROLLBACK.md`）。本文件保留为打包阶段记录。

日期：2026-12-19  
工作版本：`alpha2.0.0.2-dev`（未冻结）  
最终 DLL SHA256：`08BB3B55880DE97E59271010E9FE01EBECF2C8997A648E24E6BC085E7112AB14`  
最终 pak：`main_el.pak`  
main_el.pak SHA256：`2A9147CD95CCBDB4B11EA13DE85EEAE6292A8CCB512D95FCEAC7AE6FD9A895B8`  
main_el.pak 大小：25,652,009 字节  
原版 PlantsVsZombies.exe SHA256：`BFB456FCF66D66C569B94073B7D359920AED08E548D1565C4D39A2F6EBAA2F6E`  
已补丁 PlantsVsZombies.exe SHA256：`C8F7D869B3CA944A430899A57E3E8A1CE14DE93AB06232269CC06E07E9CB3193`

## 1. 目标与结果

- 将原版（`PvZ_Tools_v2.6.0\6b259971`，即 `pak\原\main.pak` 解包数据）基础资源、5077 的 `background7.jpg` / `background8.jpg` 以及带 BACKGROUND7/8 的 `properties/resources.xml` 重新打包。
- 新的资源包命名为 **main_el.pak**，游戏启动时实际打开并读取它；不再读取 `main.pak`，也不再读取松散资源。
- 未修改 `pak\原\main.pak`、`pak\红\main.pak` 或 `main.pak.bak`（原版 pak 备份）。
- 已将原版 `PlantsVsZombies.exe` 中唯一一处 `main.pak` 文件名改为 `main_el.pak`（原因见第 3 节）；原版 exe 保存在本目录 `PlantsVsZombies.exe.original`。

## 2. PAK 结构与本包内容

格式由 PvZ Toolkit 的 PAK 实现确认（参考 7 节）：

- 整个文件按字节 XOR `0xF7`；
- 8 字节头：magic `0xBAC04AC0`、version `0`（均为小端）；
- 索引记录：`0x00` 标志 + 1 字节路径长度 + UTF-8 路径（反斜杠）+ uint32 文件大小 + uint64 FILETIME；
- 一个字节结束标志 `0x80`；
- 按索引顺序紧密排列的文件原始内容数据（不压缩）。

构建参数：

- 基础：原版 `6b259971` 的 2413 个文件（含原版 `properties/LawnStrings.txt` 和 `properties/resources.xml`）。
- 覆盖：`properties/resources.xml` 改为 5077 清单（基础 + BACKGROUND7/8 两行，41,058 字节）。
- 新增：`images/background7.jpg`、`images/background8.jpg`。
- 总计 2415 个文件。除新增两张背景外，索引顺序与原版 `main.pak` 完全一致（背景 7/8 顺序插入在 images 中）。
- 原版 pak 不包含 `properties/partner.*`，本包也不包含；它们继续以 loose 形式留在游戏根目录的 `properties` 文件夹。
- 包内容与之前验证过的原版贴图资源一致；5077 的两张六行背景和对应清单条目均在包内。

重建命令：

```powershell
python pack_main_el.py `
  --base-cache "D:\...\PvZ_Tools_v2.6.0\6b259971" `
  --loose-root "D:\...\mod_source\main_el-pak-20261219\pak-inputs" `
  --stage "<临时目录>" `
  --out "<输出目录>\main_el.pak"
```

- `pak-inputs/properties/resources.xml`：5077 清单（BACKGROUND7/8）。
- `pak-inputs/images/background7.jpg`、`background8.jpg`：5077 背景。
- 脚本会逐文件校验打包内容。

## 3. 为什么必须修 exe（而不是只在 bass.dll 里改）

经逆向和实测：

- 游戏 exe 中 `main.pak` 字符串位于 VA `0x6712A8`，唯一引用为 `0x553D7D: push 0x6712A8`；
- 该调用点构建 String 后调用 `0x5D7D90`，后者通过 IAT `0x652114` 的 `CreateFileA` 打开 pak，并解析/注册资源；
- 游戏启动顺序中，pak 在这个阶段已经被打开；而本 mod 的 `bass.dll` 不是 exe 的静态导入，而是在之后才被加载。因此：
  - 在 `bass.dll` 的 `DllMain` 里把 `0x553D7D` 的立即数改为 `main_el.pak` **太晚**，引擎仍会打开 `main.pak`（已实测：新 DLL + 只有 main.pak 时能启动；新 DLL + 只有 main_el.pak 时报 `Resource file not found: properties\resources.xml`）。
  - 正确做法是在启动前改掉 exe 中的文件名字面量。

已实施的 exe 补丁：

- 文件偏移 `0x2712A8`（VA `0x6712A8`）处原 12 字节：
  `6d 61 69 6e 2e 70 61 6b 00 00 00 00`（`main.pak\0\0\0\0`）；
- 替换为 12 字节：
  `6d 61 69 6e 5f 65 6c 2e 70 61 6b 00`（`main_el.pak\0`）；
- 紧随其后的 `Notify` 字符串（VA `0x6712B4`）未被触碰；
- 只改了这 12 字节，exe 大小不变。可用本目录 `patch-exe-main-el.py` 重现。

因为此修改，**不要把未打补丁的原版 exe 和只保留 main_el.pak 的目录混用**：原版 exe 会去找 main.pak。若恢复原版 exe，需要恢复 `main.pak`（原版备份 `main.pak.bak` 或把 main_el.pak 改名）或恢复 loose 资源。

## 4. 当前真实安装布局

游戏根目录（D:\Program Files (x86)\Plants_Vs_Zombies_V1.0.0.1051_EN\Plants_Vs_Zombies_V1.0.0.1051_EN）：

- `main_el.pak`：当前唯一被读取的资源包（25,652,009 字节）。
- `main.pak`：不存在（没有让原版 exe 或旧流程重新读取）。
- `main.pak.bak`：原版 `pak\原\main.pak`（25,020,334 字节，SHA256 `437AC2F2…`），保留作备份。
- `bass.dll`：`alpha2.0.0.2-dev`，SHA256 `08BB3B55…`。
- `PlantsVsZombies.exe`：已执行上述 12 字节补丁。
- `properties/`：仅保留 `partner.xml`、`partner.xml.sig`、`partner_logo.jpg`；`resources.xml` 与 `LawnStrings.txt` 已移出。
- `images/compiled/data/particles/reanim/sounds`：已移出游戏根目录；当前不存在 loose 资源树。
- `mod_source/`：保留旧 loose 模式快照与本次 pak 快照。

移出的 loose 资源备份（本次部署前从游戏根目录移出，内容为原版 6b + 5077 两张背景 + 5077 清单/原版 LawnStrings）：

`%USERPROFILE%\AppData\Local\Temp\pvz_sens_build\backup\real-loose-prepak-20261219-055322`

该备份包含：`compiled` 250、`data` 42、`images` 273、`particles` 79、`reanim` 1599、`sounds` 170、`resources.xml`、`LawnStrings.txt` 和原始 exe。

## 5. 验证（真实安装，pak-only）

验证条件：游戏根目录中 **没有 `main.pak`、没有六类 loose 资源目录、没有 loose `properties/resources.xml` / `LawnStrings.txt`**，只有 `main_el.pak` 和 `properties` 里的 partner 文件。

- 启动：`bass.dll` 日志出现 `present surface`，随后出现 `bg6: extra background images loaded: ...`；窗口正常，无 `crash.txt`。
- 管理器：进入 Advanced... 后 List 页正常，显示用户原有的 2 个存档；界面贴图为原版；弹窗/绘制正常。
- D6E（测试名 T49，Day-6Rows）：`manager create ... bg=10` → `prepare new` → `modal wait returned 1001` → `StartChallenge returned` → `mode: board ... bg=10` → `bg6: six-row board bg=10 extra images=...`；进入六行白天背景的 Choose Your Plants，无 crash。
- N6E（测试名 T50，Night-6Rows）：`bg=11` → `StartChallenge returned` → `mode: board ... bg=11` → `bg6: six-row board bg=11 extra images=...`；进入六行夜晚背景的 Choose Your Plants，无 crash。
- 两次测试均在自动保存前退出，未生成 T49/T50 `.dat`；`userdata\endless` 只有用户原有 `1.dat`、`1111.dat`，两者 SHA256 未变。
- 先前在 loose 模式下用同一 DLL 验证过的 Close/reopen/Load 行为保持不变；本次资源包化只改变了资源来源。

证据文件：

- `screenshots\real_pak_manager_list.png`
- `screenshots\real_pak_d6e_t49.png`
- `screenshots\real_pak_n6e_t50.png`
- `verification-real-pak-n6e-t50.log`

## 6. 回退与后续使用

- 替换资源包：直接用新的打包结果覆盖游戏根目录 `main_el.pak` 即可，无需重新改 exe。
- 保留 main_el.pak、恢复原版 exe（不推荐）：游戏会重新寻找 `main.pak`；可将 `main_el.pak` 重命名为 `main.pak`，或恢复 loose 资源。
- 完全回退到原版游戏：
  1. 用 `PlantsVsZombies.exe.original`（或 backup 目录里的原始 exe）覆盖游戏根 `PlantsVsZombies.exe`；
  2. 将 `main.pak.bak` 改回 `main.pak`；
  3. 删除/移走 `main_el.pak` 和任何恢复的 loose 资源；
  4. 原版安装的 `properties` 内容按备份恢复。
- 回退到 D6E 修复的 loose 模式：
  - 使用 `mod_source\d6e-fix-20261219\bass.dll`（08BB）或原始回溯 exe；恢复 loose 资源（源可从 `real-loose-prepak-20261219-055322` 或 `6b259971` + 两背景获得）；确保 exe 里不是 `main_el.pak` 或者同时保留对应文件。
- 原始安装备份（含原版 main.pak、alpha2.0.0.1 DLL、原版 exe）：
  `%USERPROFILE%\AppData\Local\Temp\pvz_sens_build\backup\real-install-pre-d6e-deploy-20261219-050213`
- 冻结 alpha2.0.0.1（原稳定技能 `pvz-mod-alpha2.0.0.1-stable`）目录未被改动；当前工作版本仍为 `alpha2.0.0.2-dev`。

## 7. 参考

- PvZ Toolkit PAK 实现（本包采用的索引/结束标记/XOR 格式依据）：  
  https://github.com/lmintlcx/pvztoolkit  
  https://github.com/lmintlcx/pvztoolkit/blob/master/src/pak.cpp
- PvZ `main.pak` 格式的独立解包脚本（用于核对）：  
  https://gist.github.com/a-sakharov/5ccb418f8037855eeeecac6fc0345ed6
- 旧 loose 模式修复记录（D6E/N6E、原版资源来源核对）：  
  `..\d6e-fix-20261219\HANDOFF-D6E-N6E.md`
  `..\d6e-fix-20261219\RESOURCE-SOURCE-VERIFICATION.md`
