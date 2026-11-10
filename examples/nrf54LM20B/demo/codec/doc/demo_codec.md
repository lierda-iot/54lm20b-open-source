# ES8311 录音与回放测试

**当前默认运行外部 Flash 歌曲播放模式**，上电校验已上传歌曲并播放一次，详见
[Flash 播放说明](flash_playback.md)。上传歌曲见 [PCM 上传说明](pcm_upload.md)，
独立 Flash 自检见 [Flash 测试说明](flash_test.md)。
四个模式互斥；将 `prj.conf` 的 `CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y` 替换为
`CONFIG_CODEC_DEMO_RECORD_PLAYBACK=y` 后重新编译，可运行本文的录音与回放流程。

本例程验证板载麦克风录音和耳机回放：MIC101 → ES8311 ADC → I2S →
nRF54LM20B RAM，再通过 I2S → ES8311 DAC → J102 回放。
用户已确认本次实际芯片为 **ES8311**。沿用既有接线，I2C 7 位地址为 `0x18`。
参考库的 `0x30` 是包含读写位的地址形式，不能直接填入 Zephyr I2C 地址。

上电后执行一次：**准备 3 秒 → 启动录音并丢弃前 200 ms → 保存 3 秒 →
停止录音并统计 → 暂停 1 秒 → 回放 → 停止**。再次录音需要复位开发板。
不同时录音和播放，不生成文件，不进行编码压缩。

采样率 16 kHz、16 位有符号小端 PCM、两个 I2S 时隙，MCLK 为 4.096 MHz，
LRCK 为 16 kHz，BCLK 为 512 kHz。例程配置麦克风增益 42 dB、播放音量 80%。
首次使用 0 dB 贴近说话时，实测峰值只有 65、RMS 为 7，回放听不到；
因此将测试增益调为 30 dB，用于对比采样幅度和声音响应，实际效果待上板验证。
此调整不能证明麦克风偏置、输入连接或数字接收已经正常。
30 dB 实机回放已能听到贴近讲话，峰值 1961、AC_RMS 343、无削顶；
用户反馈 40 cm 正常讲话听不到，贴近回放仍小，因此继续调为 42 dB。
相比 30 dB 增加 12 dB，理想幅度约提高 4 倍，也会提高底噪；40 cm 效果待实测。
3 秒双时隙录音占用 192000 字节静态 RAM。录音时持续读取，包括前 200 ms，避免溢出。
结束后打印两个时隙的最小/最大值、峰值、均值、RMS、去直流 RMS、零样本及削顶计数。
默认按去直流能量选择较活跃的时隙，回放时复制到两个 TX 时隙。
能量较大只能辅助选择时隙，不能代替确认实际声音；全零或恒定数据会告警。

控制台提示如下；读写、初始化或停机失败时报告错误并中止，不打印成功结束提示：

```text
[REC] Get ready: recording starts in 3 seconds
[REC] Recording starts; speak now! First 200 ms are discarded
[REC] Recording finished: 3 s, 48000 frames, 192000 bytes
RX slot 0: ...
RX slot 1: ...
Playback uses RX slot ...
[PLAY] Playback starts: 3 s, volume 80%
[PLAY] Playback finished
Test finished; reset the board to record again
```

`write` 成功表示已排队，`stop` 会丢弃队列，因此尾部额外送入 512 ms 静音并等待
512 ms，再停止输出。该等待针对当前 Zephyr 后端固定队列深度；后续扩大队列或
改变采样格式时需重新评估，不能将它视为通用的 drain 接口。

## 接线

| 信号 | LM20B 引脚 |
| --- | --- |
| SDA / SCL | P1.02 / P1.07，I2C21 |
| MCLK / BCLK / LRCK | P1.03 / P1.04 / P1.00 |
| MCU 音频输出 → Codec DIN | P1.06 |
| Codec ASDOUT（7 脚）→ MCU 音频输入 | P1.05，外设板网名 CODEC_I2S_DIN |
| Codec 电源使能 | P1.19，沿用固定 regulator |

没有增加独立 PA 控制脚。扬声器/功放按实际 ES8311 模组的音频输出连接，
不要直接沿用旧 ES8375 的引脚号说明来接 ES8311 芯片。设备树中的芯片声明
已改为 `everest,es8311`，并在编译时检查所选驱动与该声明一致。

### 板载麦克风 MIC101

按上述原理图第 3 页使用板载模拟麦克风时，跳帽连接为：

| 跳帽 | 短接 | 用途 |
| --- | --- | --- |
| P101 | 2—3 | 由 VCC_3V3 经 R102/R103 给麦克风偏置供电 |
| P102 | 1—2 | MIC101 正端经 C112 接 ES8311 MIC1P |
| P103 | 2—3 | MIC101 负端经 C114 接 ES8311 MIC1N |

外部 MIC_P/MIC_N 接法需按实际麦克风另行选择跳帽，避免同时连接两种输入。
J102 的 MIC（1 脚）在本原理图接 AGND，耳机仅用于监听，耳麦麦克风不能从这里录入。

### 外设板耳机输出

按[外设板原理图](../../../../../docs/ES8311/LSDWNTT-ADP-A4-01_V02.pdf)第 3 页，耳机座为 J102，
信号路径为 ES8311 OUTP（12 脚）→ P105 的 3 脚 → 跳帽短接 P105 的 2—3 脚
→ C123（2.2 µF）→ R112（0 Ω）→ J102 的 LEFT（4 脚）和 RIGHT（3 脚）。
J102 的 GND（2 脚）连接 AGND，AGND 通过 R101（0 Ω）与数字 GND 单点连接。

ES8311 是单声道 Codec，本例程回放时将选定的录音时隙复制到两个 I2S 时隙；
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
`prj.conf` 可修改：

- `CONFIG_CODEC_DEMO_RECORD_SECONDS=3`：录音时长，1～5 秒，每秒占 64000 字节。
- `CONFIG_CODEC_DEMO_MIC_GAIN_DB=42`：麦克风增益，0～42 dB，必须为 6 的倍数。
- `CONFIG_CODEC_DEMO_PLAYBACK_SLOT=-1`：自动选择；0/1 可强制指定 RX 时隙。
- `CONFIG_CODEC_DEMO_VOLUME=80`：回放音量，不改变录音增益。

## 上板检查

1. 核对 MIC101 跳帽、ASDOUT→P1.05、耳机插紧及 P105 的 2—3 短接。
2. 烧录后查看控制台，看到 `[REC] Recording starts` 后对 MIC101 说话约 3 秒。
3. 看到 `[REC] Recording finished` 后停止说话；看到 `[PLAY] Playback starts` 时听耳机。
4. 回放应能辨认刚才的说话内容，并出现 `[PLAY] Playback finished`。复位后换一段话重复。
5. 全零/恒定数据优先检查 ADC 输出、P1.05 和麦克风输入/偏置；有波动但无语音时，
   分别尝试强制 RX slot 0/1，检查跳帽并比较说话与安静时的 AC_RMS。
   声音太小可逐步提高麦克风增益，出现削顶告警则降低增益。保留完整日志及首条错误。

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

读写异常会记录错误码与本次传输字节数，然后尝试停止并关闭 Codec，
不自动反复重启掩盖故障。若底层停止失败则保留资源，复位后再测试。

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

## 录音测试代码验证（2026-11-05）

- 本机 NCS v3.4.0 / Zephyr 4.4.0、nRF54LM20B 编译链接通过。
- 默认 3 秒配置：Flash 63388 B，RAM 243256 B，占 511 KiB RAM 的 46.49%。
- 临时主机模拟检查通过：正常录音回放、预热丢弃、去直流时隙选择、双 TX 时隙复制、
  尾部静音，以及读超时/短读、短写/写错误、启动失败、播放初始化失败、停止失败共 9 种场景。
  使用地址和未定义行为检查；当前环境不支持 LeakSanitizer，执行时关闭了泄漏检查。
- 未烧录，麦克风采集、实际录音音量与回放内容仍需上板验证。以上主机检查不替代硬件测试。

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
