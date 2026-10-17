# OpenSDK for nRF54L / Zephyr

本目录是统一Git仓库根目录，主分支为`master`。组件和产品示例在同一仓库维护，不使用子仓库或submodule。

## 目录

| 路径 | 用途 |
| --- | --- |
| `component/` | 已接入的器件驱动、软件时钟、第三方LVGL及后续公共API/平台适配目录 |
| `component/basePkg/ncs/` | 本机NCS west工作区位置，源码不直接纳入本仓库 |
| `examples/nrf54LM20B/demo/demo_dzbj/` | 产品app、独立demo、LVGL适配与资源；硬件驱动和LVGL核心已归入component |
| `config/`、`rules/` | 公共配置及构建规则的预留位置 |
| `tools/` | 项目工具与本机工具链位置，工具链安装内容不纳入Git |
| `docs/` | SDK通用文档的预留位置 |
| `gccout/` | 本机构建产物，不纳入Git |

架构方案见[OPENSDK_FRAMEWORK.md](examples/nrf54LM20B/demo/demo_dzbj/docs/OPENSDK_FRAMEWORK.md)，构建及依赖说明见[项目README](examples/nrf54LM20B/demo/demo_dzbj/README.rst)。空目录使用`.gitkeep`保留。

参考Cat.1组件源码的分析、公共接口契约、Zephyr适配与分阶段迁移方案见[组件开发设计](docs/COMPONENT_DEVELOPMENT_DESIGN.md)。

## 编译

在本目录执行：

```bash
make build
# 或 ./examples/nrf54LM20B/demo/demo_dzbj/build.sh
```

默认使用已安装的NCS `v3.4.0`及匹配工具链。SDK/工具链位置支持环境变量覆盖，脚本优先选择本工作区内的完整安装。产物位于`gccout/demo_dzbj/v3.4.0/build/zephyr/`。

## Git历史与日常开发

原`dzbj_demo`仓库的历史和提交号保持不变。历史提交中的文件位于当时的仓库根目录；本次目录迁移后位于`examples/nrf54LM20B/demo/demo_dzbj/`，后续提交统一在本仓库进行。本轮目录及LVGL适配拆分已完成；统一SDK公共API和独立Zephyr HAL后续实施。

查看跨迁移的单文件历史可以使用：

```bash
git log --follow -- examples/nrf54LM20B/demo/demo_dzbj/app/src/user_main.c
```

NCS由west管理，不将其庞大源码和内部Git数据重复提交到本仓库。实际升级时应记录冻结manifest、NCS提交和匹配工具链，落实方式见架构文档。

组件迁移后的实际位置、构建模式和验证记录见[组件迁移记录](docs/COMPONENT_MIGRATION.md)。`make sqspi`构建独立sQSPI模式，`make test`执行现有主机回归。

`make lcd`构建独立GC9B72小球动画，默认局部刷新、目标120次写入/秒；`make lcd-bench`构建原有全屏填色、全屏像素传输和局部刷新测速。使用方法见[LCD例程说明](examples/nrf54LM20B/demo/demo_lcd/doc/demo_lcd.md)。
