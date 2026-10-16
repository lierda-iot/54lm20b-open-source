# OpenSDK for nRF54L / Zephyr

本目录是统一Git仓库根目录，主分支为`master`。组件和产品示例在同一仓库维护，不使用子仓库或submodule。

## 目录

| 路径 | 用途 |
| --- | --- |
| `component/` | 公共API、平台适配、器件驱动及第三方组件的目标位置 |
| `component/basePkg/ncs/` | 本机NCS west工作区位置，源码不直接纳入本仓库 |
| `examples/dzbj_demo/` | 已迁入的现有工程，暂时保留原源码布局 |
| `config/`、`rules/` | 公共配置及构建规则的预留位置 |
| `tools/` | 项目工具与本机工具链位置，工具链安装内容不纳入Git |
| `docs/` | SDK通用文档的预留位置 |
| `gccout/` | 本机构建产物，不纳入Git |

架构方案见[OPENSDK_FRAMEWORK.md](examples/dzbj_demo/docs/OPENSDK_FRAMEWORK.md)，构建及依赖说明见[项目README](examples/dzbj_demo/README.rst)。空目录使用`.gitkeep`保留。

## 编译

在本目录执行：

```bash
./examples/dzbj_demo/build.sh
```

默认使用已安装的NCS `v3.4.0`及匹配工具链。SDK/工具链位置支持环境变量覆盖，脚本优先选择本工作区内的完整安装。产物位于`gccout/dzbj_demo/v3.4.0/build/zephyr/`。

## Git历史与日常开发

原`dzbj_demo`仓库的历史和提交号保持不变。历史提交中的文件位于当时的仓库根目录；本次目录迁移后位于`examples/dzbj_demo/`，后续提交统一在本仓库进行。组件分层拆分尚未完成。

查看跨迁移的单文件历史可以使用：

```bash
git log --follow -- examples/dzbj_demo/src/main.c
```

NCS由west管理，不将其庞大源码和内部Git数据重复提交到本仓库。实际升级时应记录冻结manifest、NCS提交和匹配工具链，落实方式见架构文档。
