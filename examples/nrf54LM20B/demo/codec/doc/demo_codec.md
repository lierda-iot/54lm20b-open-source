# ES8311 播放测试

本例程只验证播放链路：nRF54LM20B TDM → 标准 I2S → ES8311 → 板上音频输出。
用户已确认本次实际芯片为 **ES8311**。沿用既有接线，I2C 7 位地址为 `0x18`。
参考库的 `0x30` 是包含读写位的地址形式，不能直接填入 Zephyr I2C 地址。

上电后循环播放 **500 Hz 正弦音：响一秒、静音一秒**。采样率 16 kHz，
16 位有符号小端 PCM，左右两个 I2S 时隙数据相同。MCLK 为 4.096 MHz，
LRCK 为 16 kHz，BCLK 为 512 kHz。测试音峰值为 8192，约 -12 dBFS，默认音量 95%。
相比原测试音，PCM 幅度提高 6 dB，默认 Codec 数字音量也提高约 4.5 dB。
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

### 外设板耳机输出

按 `docs/LSDWNTT-ADP-A4-01_V02.pdf` 第 3 页，耳机座为 J102，
信号路径为 ES8311 OUTP（12 脚）→ P105 的 3 脚 → 跳帽短接 P105 的 2—3 脚
→ C123（2.2 µF）→ R112（0 Ω）→ J102 的 LEFT（4 脚）和 RIGHT（3 脚）。
J102 的 GND（2 脚）连接 AGND，AGND 通过 R101（0 Ω）与数字 GND 单点连接。

ES8311 是单声道 Codec，本例程将相同 PCM 写入两个 I2S 时隙；
原理图中的耳机左右触点也接同一信号，不提供独立立体声输出。
仅一边有声或触碰、拿起板子才有微弱声音时，先确认 P105 的 2—3 跳帽、
J102 插头接触及耳机地回路，再检查 C123、R112 和左右触点的实际连通性。
不通过交换 I2S 左右数据或大幅提高数字增益来掩盖连接问题。

图中 C127 标为 2.2 µF、接在耳机信号与 AGND 之间，而另一支路 C120 标为 2.2 nF，
应核对 C127 的实装值。较大的并联电容会增加音频负载；C123 与低阻耳机的组合
也会衰减低频。默认测试音调低不等于修复模拟输出链路。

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

平台层会打印实际 I2C 控制器、7 位地址，以及失败的寄存器、错误码和耗时。
`-116` 表示 `ETIMEDOUT`；当前 TWIM 单次传输超时为 500 ms，初始化失败后
的寄存器回滚也可能超时，因此约一秒后报告初始化失败不代表等了一秒的音频时钟。
若出现 `I2C write/read failed`，先检查 SDA=P1.02、SCL=P1.07 的接线、上拉电源、
空闲高电平及是否被拉低，再核对 Codec 数字/模拟供电和使能 P1.19。
普通地址 NACK 在当前 TWIM 驱动中返回 `-EIO`，不能仅根据 `-116` 判定地址错误。
若出现 `Codec audio stop timed out`，则检查 TDM 停止中断和 DMA 回收路径。

音频接口启动后、Codec 寄存器访问前会打印 TWIM 的 `ENABLE`、`PSEL.SCL`、
`PSEL.SDA`，以及对应 GPIO 输入电平与 `PIN_CNF` 原始值。当前接线应显示
`PSEL.SCL=0x00000027`（P1.07）、`PSEL.SDA=0x00000022`（P1.02）。
I2C 访问失败后也会打印快照，但此时 SDK 已尝试总线恢复，不代表失败瞬间的状态。
SDA 未变化而 SCL 有脉冲时，应确认波形是否来自约 500 ms 超时后的最多 9 个恢复脉冲；
这些快照不改变引脚映射、上拉或驱动事件。

P1.02 同时是 LM20B 的 NFC2 引脚，复位后默认启用 NFC pad 功能。
即使 TWIM 的 PSEL 和 GPIO 的 PIN_CNF 正确，未释放 NFC pad 也不能用于 SDA。
本例程在 overlay 中通过 `&nfct { status = "disabled"; };` 关闭 NFC，
通过 `&uicr { nfct-pins-as-gpios; };` 释放 NFC 引脚，
SDK 在系统启动时将 `NFCT.PADCONFIG` 清零。
诊断日志会显示此寄存器，bit 0 应为 0（GPIO）；为 1 则仍处于 NFC 模式。
单独关闭 NFC 协议栈或仅配置 PSEL 不能替代这项 pad 配置。

此硬件没有外部 32.768 kHz 晶振，例程显式使用内部 LFRC/GRTC LFLPRC，
并关闭需要 HFXO 的低频校准；这项配置修正本身不能证明 I2C 超时已经解决。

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

## 实机问题与结果（2026-11-05）

用户确认：释放 P1.02 的 NFC pad 后，I2C 初始化超时消失；随后发现 DIN 数据线
绝缘破损、铜丝碰到相邻线路，导致无声或声音异常；最后的单耳有声是耳机插头
未插紧，完全插入后两边均有声音。J102 和 P105 的 2—3 短接已由用户确认。
当前播放链路基本跑通，长期稳定性和录音尚未验证。

完整现象、证据、已确认原因与排查边界统一记录于
[工程问题记忆文件](../../dzbj/docs/project_memory.md) 第 17 节，避免将排查猜测当作最终原因。

## 跨机器验证

本提交用于跨机器验证，目前仅完成上述本机检查，尚未在另一台机器复现。
另一台机器需准备匹配的 NCS、工具链及 Python 依赖，通过既有环境变量指定
安装位置。工程默认 v3.4.0 与本机验证 v3.4.1 有版本差异，需分别记录结果；
跨机器环境复现仍待完成；上述用户反馈已确认当前硬件的实际双耳播放，
不等于 Windows 构建、其他板卡或长期稳定性均已验证。
