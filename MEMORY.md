# LeafVZ 项目记忆

## 热点

- 当前版本为 [3.1.2-alpha](.docs/version/3.1.2-alpha.md)。[场地配乐](.memory/场地配乐.md)记录三种泳池布局的区分。[构建说明](.docs/BUILD.md)列出依赖。
- 根目录 `CHANGELOG.md` 仅在本地记录改动。阶段归纳时按 [dreaming](.agents/skills/dreaming/SKILL.md) 整理。

## 总体目录

| 入口 | 用途 |
| --- | --- |
| [主题记忆](.memory/INDEX.md) | 查阅维护经验和常见误判 |
| [项目文档](.docs/INDEX.md) | 查阅设计文档和参考资料 |
| [版本记录](.docs/version/AGENTS.md) | 按版本查阅发布内容和验证记录 |
| [第三方源码](.third-party/INDEX.md) | 查看 [stabledecompile](https://github.com/InLiothixi/stabledecompile) 的本地联接与子模块用法 |
| [工具脚本](scripts/INDEX.md) | 编译、资源打包、部署、游戏 ZIP 归档与二十四炮计划预览 |
| [技能索引](.agents/skills/README.md) | 查阅项目技能 |
| [待办](TODO.md) | 跟进待核实的资料 |

## 补记

- `.docs/` 只收录设计文档和参考资料，统一由 `INDEX.md` 索引。项目介绍保留在根目录 `README.md`。
- 各目录的 `INDEX.md` 只索引本目录及其子目录中的文件。检查链接时同时核对文件是否存在、路径是否在索引范围内。
- 版本文档采用 `数字-阶段` 命名，如 `2.1.3.5-alpha.md`。同号增补放在同一页，日志与归档标识保留原写法。
- 玩家指南统一维护在根目录 [README.md](README.md)。原文件清单暂存于 [AGENTS.md](AGENTS.md)，等项目结构调整后再修订。
- 源码快照在项目根目录的 `mod_source/`，外部工具与资源包备份分别存放在 `.local/tools/` 和 `.local/backup/`。
- 部署只读取所选产物目录最近一次成功生成的 `leafvz-build.json`。旧快照使用单独输出目录，避免覆盖正在使用的版本。
- 导入成品、部署、整包 ZIP 和测试都要显式传入 `--game-file-dir`。部署备份默认存放在产物目录下的 `backup/`。
- 1051 的「昼夜颠倒」借用模式 37，单独占用存档文件编号 83；后续扩展模式请避开该编号。新档的卡槽数量受进度限制，固定手牌挑战要在建卡槽时指定数量。详见[设计记录](.docs/ECLIPSE.md)。
- 1051 的原生定义表有 53 种植物和 33 种僵尸。运行时撑杆跳编号为 3，铁桶为 4，不能用存档管理界面的显示顺序代替。日间场景下的两用蘑菇还需在种下后解除原生休眠。
