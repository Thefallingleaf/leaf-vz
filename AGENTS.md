# LeafVZ 项目 Agent 指南

## 开工

- [记忆入口](MEMORY.md)
- [记忆索引](./.memory/INDEX.md)
- [文档索引](./.docs/INDEX.md)

## 硬性规则

- `AGENTS.md` 和 `README.md` 默认只读，未经用户明确授权不得修改。
- `.docs/` 仅存放设计文档、参考资料及索引。各 `INDEX.md` 只收录本目录及子目录的文件。
- 文档变动时同步索引和引用，检查链接与索引范围。
- 每次修改后将改动和验证结果**必须**简短追加到本地 `CHANGELOG.md`。可复用的结论写入 `MEMORY.md` 的「补记」。

## 功能迁移与复刻

- 必须先完整复刻目标 UI，再接入功能。覆盖外观、布局、数据表、字体与绘制管线、控件反馈、滚动和输入命中。唯一例外是目标 UI 极其丑陋。
- 禁止按现有功能简化或调整 UI。复刻 5077 时沿用原窗口类、虚表、游戏字体绘制、数据表和长页滚动，禁止拆页或自绘替代。
- 方案、文档及交接同样遵守 UI 优先顺序。

---

暂存原文件清单，项目结构调整后再修订。当前安装信息见[版本核对](.docs/版本核对.md)。

以下清单保留自 [2.1.3.6-alpha](.docs/version/2.1.3.6-alpha.md)。[2.2.0-alpha](.docs/version/2.2.0-alpha.md) 更新了 `bass.dll`，沿用该版的资源包和 EXE。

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
