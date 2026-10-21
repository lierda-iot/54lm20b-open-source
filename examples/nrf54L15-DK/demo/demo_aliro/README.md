# nRF54L15 DK Matter + Aliro

从 `Aliro_demo/ncs-door-lock-and-access-control` 的 Matter + Aliro 应用迁入。
协议核心和共享服务位于 OpenSDK `component/`，本目录保留产品启动、Matter 数据模型、板级配置和多镜像构建配置。

## 编译

需要本机已有的 NCS v3.4.0、工具链 `fbf7391cab` 和 OpenSDK 上级目录 `.venv`。
实际使用的 SDK 提交与依赖见 [SOURCE.md](../../../../component/thirdparty/aliro/opensdk/SOURCE.md)。

```bash
cd /home/rogen/zephyrproject/open_sdk/examples/nrf54L15-DK/demo/demo_aliro
./build.sh                  # 增量构建，首次自动配置
./build.sh -p always        # 手动清理后全量构建
```

也可在 OpenSDK 根目录执行 `make aliro` 或 `make aliro PRISTINE=always`。
默认板型 `nrf54l15dk/nrf54l15/cpuapp`，默认使用 sysbuild，实时输出 Ninja 步骤和百分比。
日志保存到 `gccout/demo_aliro/v3.4.0/build.log`，构建目录为 `gccout/demo_aliro/v3.4.0/build/`。

```bash
# west 参数在 -- 前，CMake 参数在 -- 后。
./build.sh -- -DFILE_SUFFIX=release
```

release 自动使用独立目录 `gccout/demo_aliro/v3.4.0/release/`；其功能配置来自原始 `prj_release.conf`，
不保证与 debug 的 MK8000 配置相同。首版验收范围为默认 debug 的 Matter + Aliro + MK8000。
临时 `-DCONFIG_...` 覆盖会保留在该构建目录的缓存中，恢复文件配置时执行 pristine。
可通过 `NCS_BASE`、`TOOLCHAIN_BASE`、`VENV_DIR`、`BOARD`、`BUILD_DIR` 覆盖环境及输出位置。
切换 SDK、板型或移动目录后需使用新构建目录或 pristine。

## 烧录

```bash
./download.sh --dry-run       # 校验所有域的镜像并显示命令，不访问硬件
./download.sh                # 按 sysbuild 顺序烧录
./download.sh --release      # 使用 release 目录已有产物
./download.sh -- --dev-id 设备序号
```

默认 runner 为 nrfutil，可用 `RUNNER=jlink` 更改。
脚本使用 `west flash --no-rebuild`，从 sysbuild 根目录加载 `domains.yaml`，
按依赖顺序处理 MCUboot、Matter factory data 和应用签名镜像。
主应用 image 名由 Zephyr 根据目录确定为 `demo_aliro`，不能继续使用原始
`matter-aliro-door-lock-app_...` CMake 参数前缀，应改为 `demo_aliro_...`。
不通过仅烧录某一个 `zephyr.hex` 代替完整 sysbuild 烧录。

## 组件调用

公开接口：[opensdk/aliro.h](../../../../component/thirdparty/aliro/opensdk/include/opensdk/aliro.h)。

- `sdk_aliro_init()`：初始化 PSA 和 Aliro 集成，成功后进入 READY。
- `sdk_aliro_start()`：已配置 Reader identifier 和私钥后启动传输；未配置返回 `-ENODATA`。
- `sdk_aliro_stop()`：停止传输。
- `sdk_aliro_get_state()`：查询 UNINITIALIZED/READY/RUNNING/FAILED。
- `sdk_aliro_set_event_callback()`：在启动前注册生命周期状态通知。
- `sdk_aliro_set_time_provider()`：可选 UTC 秒来源；默认继续使用 Matter 时钟和原 Last Known Good Time 逻辑。

生命周期 API 仅从线程调用，内部序列化；通知回调在调用线程中、解锁后执行，不应阻塞。
初始化失败不自动重试部分初始化，保持 FAILED，需要排查并重启设备。
当前产品在 Matter `AppTask::StartApp()` 中初始化 Aliro，配置 Reader 后由组件工作队列启动；保留原启动时序。
锁动作仍由 `BoltLockManager` 注册原有 AccessManager 业务回调，不在协议库中硬编码应用按钮或锁策略。

`sdk_aliro_clear_storage()` 是显式清除凭据接口，应用必须先停止传输并协调凭据写入者；
其 0 返回值仅表示已调用原清理流程，底层错误由原有后端日志报告。
正常启动不会调用清除流程。

## 功能与边界

- 保留 ST25R500 NFC、BLE、MK8000 UCI UART（460800）、Matter、外部存储及原固定分区。
- Aliro 统一位于 `component/thirdparty/aliro/`：核心库在 `lib/aliro`，公共服务在 `subsys`，OpenSDK 接口和后端在 `opensdk`。原三个 `applications` 保留源码，当前 demo 单独调用组件。
- `src/matter/` 的 ZAP 模型、按键及锁业务属于应用；组件不包含 `main()`。
- Matter 相关时间、delegate、凭据桥接单独位于组件 `backends/matter/`。
- 本轮不启用 QM35、不新增纯 Aliro 产品配置，不复制外部 NCS/toolchain 或原工程构建输出。
- 默认继承原示例的测试凭据与 MCUboot 开发签名配置；产品发布配置另行设置。

主机测试：在根目录执行 `make test`，或 `python3 component/thirdparty/aliro/opensdk/tests/run_host_test.py`。
迁移及验证记录见 [ALIRO_MIGRATION_PLAN.md](../../../../docs/ALIRO_MIGRATION_PLAN.md)。

2026-10-19 已通过默认配置完整 sysbuild、pristine 复编、无修改增量构建、主机回归和三镜像烧录预览。
主应用 Flash 980976 字节、RAM 252856 字节。尚未实际烧录或验证硬件访问流程。

## 2026-10-21：第三方目录完整归位验证

Aliro 已统一放入 component/thirdparty/aliro，完整保留三个 applications 和 subsys 等源码目录；demo 继续单独调用，原 component/aliro 已移除。来源和边界见 [适配说明](../../../../component/thirdparty/aliro/opensdk/SOURCE.md)。

当前 nRF54L15 DK Matter + Aliro 默认 sysbuild 编译链接通过，包含应用、MCUboot 和 factory data。主应用 Flash 980976 B、RAM 252856 B；MCUboot Flash 43256 B、RAM 23680 B，与此前基线一致。来源完整性及生命周期/时间后端验证通过。原始另外两套应用只保留源码，尚未在 OpenSDK 中分别验收；未执行硬件烧录。
