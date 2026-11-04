# ES8311 播放测试

本例程只验证播放链路：nRF54LM20B TDM → 标准 I2S → ES8311 → 板上音频输出。
用户已确认本次实际芯片为 **ES8311**。沿用既有接线，I2C 7 位地址为 `0x18`。
参考库的 `0x30` 是包含读写位的地址形式，不能直接填入 Zephyr I2C 地址。

上电后循环播放 **1 kHz 正弦音：响一秒、静音一秒**。采样率 16 kHz，
16 位有符号小端 PCM，左右两个 I2S 时隙数据相同。MCLK 为 4.096 MHz，
LRCK 为 16 kHz，BCLK 为 512 kHz。测试音峰值约 -18 dBFS，默认音量 90%。
日志每五秒报告累计排队帧数；排队成功不等于已经实测扬声器发声。

## 接线

| 信号 | LM20B 引脚 |
| --- | --- |
| SDA / SCL | P1.02 / P1.07，I2C21 |
| MCLK / BCLK / LRCK | P1.03 / P1.04 / P1.00 |
| MCU 音频输出 → Codec DIN | P1.06 |
| Codec DOUT → MCU 音频输入 | P1.05，本例程不启用录音 |
| Codec 电源使能 | P1.19，沿用固定 regulator |

没有增加独立 PA 控制脚。扬声器/功放按实际 ES8311 模组的音频输出连接，
不要直接沿用旧 ES8375 的引脚号说明来接 ES8311 芯片。设备树中的芯片声明
已改为 `everest,es8311`，并在编译时检查所选驱动与该声明一致。

## 编译与烧录

在工程根目录、已有的 Linux/WSL 构建环境执行：

```bash
make codec
# 或
bash examples/nrf54LM20B/demo/codec/build.sh

# 先查看烧录命令；实际烧录需要探针连接
bash examples/nrf54LM20B/demo/codec/download.sh --dry-run
bash examples/nrf54LM20B/demo/codec/download.sh
```

默认增量编译。需要干净编译时使用 `make codec PRISTINE=always`。
依赖路径沿用 `NCS_BASE`、`TOOLCHAIN_BASE`、`VENV_DIR`；默认版本仍跟随
工程的 `NCS_VERSION`（当前脚本默认 v3.4.0）。本机验证用的是 v3.4.1，
不代表已升级工程统一基线。

固件位置：`gccout/demo_codec/<NCS_VERSION>/build/zephyr/zephyr.hex`。
日志位置：`gccout/demo_codec/<NCS_VERSION>/build.log`。
`prj.conf` 中的 `CONFIG_CODEC_DEMO_VOLUME` 可修改播放音量。

## 上板检查

1. 烧录后查看板级控制台，确认芯片名为 ES8311，初始化和写入没有报错。
2. 确认输出端能听到规律的“响一秒、静音一秒”，持续观察至少一分钟。
3. 没有声音时保留完整启动日志，核对 3.1 V 供电、I2C 应答、音频时钟、
   DIN 方向和实际音频输出/功放连接。优先提供第一条错误及前后日志。

播放异常会记录错误码与本次接受的字节数，然后停止并关闭 Codec，
不自动反复重启掩盖故障。本例程不会采集麦克风。

电脑端回归结果记录于下文；当前工作区已无 codec/tests 目录，本次提交不包含该测试目录。

在 Windows 的对应 NCS SDK 终端中，也可直接使用 west：

```powershell
west build --no-sysbuild -b nrf54lm20dk/nrf54lm20b/cpuapp -s examples/nrf54LM20B/demo/codec -d gccout/demo_codec/v3.4.1/build
west flash --no-rebuild -d gccout/demo_codec/v3.4.1/build
```

上述 v3.4.1 路径对应本次本机构建。使用其他 SDK 时，目录名和 SDK 环境应保持一致。

## 验证记录（2026-11-04）

- 服务层、平台层、ES8311 播放寄存器三组电脑端回归通过。
- 本机 NCS v3.4.1 / Zephyr 4.4.2，nRF54LM20B 完整编译、链接通过。
- Flash 60348 B，RAM 51272 B；固件位于上述 v3.4.1 输出目录。
- 修正 ES8311 播放启动的 SYSTEM_REG0E：从停机值 0xFF 恢复为参考启动值 0x02。
- 构建/烧录脚本语法与 make codec 命令预览通过；未实际烧录，听音结果待确认。

## 跨机器验证

本提交用于跨机器验证，目前仅完成上述本机检查，尚未在另一台机器复现。
另一台机器需准备匹配的 NCS、工具链及 Python 依赖，通过既有环境变量指定
安装位置。工程默认 v3.4.0 与本机验证 v3.4.1 有版本差异，需分别记录结果；
跨机器编译、烧录及实际听音验证均待完成，不能将本机构建通过视为实机通过。
