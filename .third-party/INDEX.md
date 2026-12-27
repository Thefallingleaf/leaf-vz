# 第三方源码索引

| 项目 | 用途 |
| --- | --- |
| [stabledecompile](https://github.com/InLiothixi/stabledecompile/tree/6d24a221ad641dd9ae8ee8ddd635acd445eadd6f) | 参考原版游戏的类、字段与函数命名。上游为 GitHub 的 `InLiothixi/stabledecompile`。 |

已有本地仓库时，可将 `stabledecompile/` 联接到现有目录。联接共享工作区，修改文件或切换分支会影响原仓库。

全新克隆且未使用目录联接时，在 LeafVZ 根目录执行以下命令，获取项目记录的子模块版本。

```sh
git submodule update --init -- .third-party/stabledecompile
```
