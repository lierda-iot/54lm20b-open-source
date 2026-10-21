# OpenSDK for nRF54L / Zephyr

本目录是统一Git仓库根目录，既有主分支为`master`，当前开发分支为`open_sdk`。组件和产品示例在同一仓库维护，不使用子仓库或submodule。

## 工程规范与环境安装

- [工程介绍与目录规范](rules/PROJECT_GUIDE.md)：各目录职责、配置位置和常用入口。
- [Git 提交规范](rules/GIT_COMMIT_RULES.md)：分支、提交内容、信息格式和验证要求。
- [编译环境与依赖安装](rules/BUILD_ENVIRONMENT.md)：需要安装的软件、固定版本、路径、构建及烧录依赖。

## 目录

| 路径 | 用途 |
| --- | --- |
| `component/` | 已接入的器件驱动、软件时钟、第三方LVGL及后续公共API/平台适配目录 |
| `component/basePkg/ncs/` | 本机NCS west工作区位置，源码不直接纳入本仓库 |
| `examples/nrf54LM20B/demo/dzbj/` | 手表及图片菜单应用、LVGL适配与资源 |
| `config/` | SDK 级公共配置预留 |
| `rules/` | 工程/提交/环境规范及公共构建规则 |
| `tools/` | 项目工具与本机工具链位置，工具链安装内容不纳入Git |
| `docs/` | SDK 架构、组件接口、移植及历史资料 |
| `gccout/` | 本机构建产物，不纳入Git |

架构方案见[OPENSDK_FRAMEWORK.md](docs/OPENSDK_FRAMEWORK.md)，早期显示/触摸移植方案见[PORTING_DETAIL.md](docs/PORTING_DETAIL.md)，构建及使用说明见[dzbj例程说明](examples/nrf54LM20B/demo/dzbj/docs/demo_dzbj.md)。空目录使用`.gitkeep`保留。

参考Cat.1组件源码的分析、公共接口契约、Zephyr适配与分阶段迁移方案见[组件开发设计](docs/COMPONENT_DEVELOPMENT_DESIGN.md)。

## 编译

在本目录执行：

```bash
make build
# 或 ./examples/nrf54LM20B/demo/dzbj/build.sh
```

默认增量编译，复用已有构建产物。需要清理后全量编译时，执行 `make build PRISTINE=always` 或 `make lcd PRISTINE=always`；直接使用脚本则执行 `./build.sh -p always`（或 `PRISTINE=always ./build.sh`）。`-p auto` 由west在必要时清理。首次构建无需额外参数。切换板型、SDK/工具链或移动工程路径后，建议手动执行一次全量编译。

CMake命令行的`-DCONFIG_...`覆盖会保留在构建目录中，恢复`prj.conf`默认配置时需执行一次全量编译。公共CMake规则会清除NCS自动生成的三个无引号加密库文件名缓存项，避免增量配置时的字符串引号错误；用户的有效引号字符串及`CLI_*`配置覆盖仍保留。

默认使用已安装的NCS `v3.4.0`及匹配工具链。SDK/工具链位置支持环境变量覆盖，脚本优先选择本工作区内的完整安装。产物位于`gccout/demo_dzbj/v3.4.0/build/zephyr/`。

## Git历史与日常开发

原`dzbj_demo`仓库的历史和提交号保持不变。历史提交中的文件位于当时的仓库根目录；本次目录迁移后位于`examples/nrf54LM20B/demo/dzbj/`，后续提交统一在本仓库进行。公共接口与Zephyr平台适配位于`component/kernel/`，器件驱动位于`component/driver/`。

查看跨迁移的单文件历史可以使用：

```bash
git log --follow -- examples/nrf54LM20B/demo/dzbj/src/user_main.c
```

NCS由west管理，不将其庞大源码和内部Git数据重复提交到本仓库。实际升级时应记录冻结manifest、NCS提交和匹配工具链，落实方式见架构文档。

组件迁移后的实际位置、构建模式和验证记录见[组件迁移记录](docs/COMPONENT_MIGRATION.md)。`make sqspi`构建独立sQSPI模式，`make test`执行现有主机回归。

`make lcd`构建独立GC9B72例程，模式由例程`prj.conf`选择。开启`CONFIG_LCD_VIDEO_BENCH`可选择全屏渐变测试，再开启`CONFIG_LCD_VIDEO_TX_ONLY`则运行纯传输测速。`make lcd-bench`构建原有全屏填色、全屏像素传输和局部刷新测速。使用方法见[LCD例程说明](examples/nrf54LM20B/demo/lcd/doc/demo_lcd.md)。统一设备选择、公共 API 及新增屏驱动方法见 [LCD 设备接口](docs/LCD_DEVICE_API.md)。

## Matter + Aliro 门禁示例

`make aliro` 构建 nRF54L15 DK 的 Matter + Aliro + MK8000 示例，默认增量编译；
`make aliro PRISTINE=always` 清理后全量编译。独立应用位于
`examples/nrf54L15-DK/demo/demo_aliro/`，使用 sysbuild。
用法、依赖和多镜像烧录见 [Aliro README](examples/nrf54L15-DK/demo/demo_aliro/README.md)，
组件边界见 [Aliro 来源说明](component/thirdparty/aliro/opensdk/SOURCE.md)。
