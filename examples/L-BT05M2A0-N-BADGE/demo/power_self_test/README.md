# BADGE 电源自检

**中文** · [English](README_EN.md)

在 L-BT05M2A0-N-BADGE 上运行一次空载电源检查。M20B 通过 I2C30 读取 nPM1300，使用 SEGGER RTT 通道 0 输出采样明细和最终结果。上电或复位后自动运行一次，结束后主线程退出，系统空闲。

无需 SIM、天线、USB 数据线或上位机命令。正常使用可仅接电池。查看 RTT 需要 J-Link。**自检通过只表示本次采样窗口内的静态读数符合启动条件**，不验证蜂窝发射峰值、瞬态压降或电池容量。

## 使用步骤

1. 在本目录运行 `.\build.ps1`。默认使用 Windows、NCS v3.4.0 和工具链 `dcbdc366a1`，可用 `-NcsBase`、`-ToolchainBase` 和 `-BuildDir` 指定路径。
2. 从源码仓库根目录的 `gccout/badge_power_self_test/zephyr/` 选择 **`zephyr.hex`** 手动烧录。保留同次构建的 `zephyr.elf`。烧录会替换当前应用，工具的全片擦除也会清除其他数据。
3. 使用 RTT 通道 0 观察本次启动。供电稳定时通常约 2.5 秒出结果。发生供电切换或需要复测时，请等待最终结果行。只需要电池冷启动结果时，先让板子独立启动，保持供电，再接 J-Link 读取，不要先复位。

本例程基于 `nrf54lm20dk/nrf54lm20b/cpuapp` 板目标和 BADGE 专用配置。启动时将 P0.04 置低，断开 P1.26/P1.25 的 UART 复用。只使用 I2C30（SCL P0.06、SDA P0.07、100 kHz）访问地址 `0x6B`，仅写采样任务与完成事件清除寄存器。不改充电、限流、稳压配置，不写入非易失存储，不启动蜂窝、LCD、触摸、音频、外部传感器、蓝牙或 USB 数据业务。

## 读取结果

在本目录运行 [read_result.py](read_result.py)，使用 Python 3、SEGGER J-Link 驱动和同次构建的 ELF。以下命令中的序列号需替换为实际探针编号，每次使用新的日志路径。先关闭其他占用探针的工具。

```powershell
# 读取现有缓冲，不复位。日志可能来自此前的一次启动。
$sn = Read-Host '请输入 J-Link 序列号'
python .\read_result.py --serial $sn --output .\logs\battery.txt

# 仅在确认目标运行本自检固件并允许复位后使用。会清空旧 RTT 缓冲再启动。
python .\read_result.py --serial $sn --reset --output .\logs\new-run.txt

# 离线解析已保存的 UTF-8 原始 RTT 日志，不连接设备。
python .\read_result.py --log .\logs\battery.txt
```

在线采集窗口为 10 秒。工具用 `arm-zephyr-eabi-nm` 从 ELF 提取 `_SEGGER_RTT`，可用 `--elf`、`--nm`、`--dll` 指定对应文件。默认 DLL 为 `C:\Program Files\SEGGER\Flasher_V938a\JLink_x64.dll`。使用 VS Code 手动查看时选 M33 和通道 0，使用本次 ELF 的地址。若缓冲已被其他终端读走，工具可能无法取得完整结果。

| 退出码 | 意义 | 后续处理 |
| --- | --- | --- |
| 0 | `PASS`，连续五组通过 | 记录此次自检结果 |
| 1 | `FAIL`，设备报告失败 | 查看同一份日志的 STAGE、RC 及失败前明细 |
| 2 | 无法判定 | 检查探针、ELF、参数和原始日志，排查日志缺失、截断或重复 |

工具将唯一的结果行输出到标准输出，错误提示写入标准错误。原始明细保存在 `--output` 指定的文件中。未指定 `--reset` 时不会主动重启，不能据此证明重新运行过一次。读取工具不执行烧录、擦除或恢复操作。

## 输出格式

每次从 `POWER_SELF_TEST BEGIN` 开始。完整样本输出递增的 N、VBAT/VSYS/VBUS（mV）、TEMP/STOP（芯片温度和停充门限，m°C）、VBUS_STATUS、DIE、CHG、ERR、RC 和中文判定。采样未完成时只报告失败步骤和错误码。下列是两种独立的结果行示例。

```text
POWER_SELF_TEST RESULT=PASS RC=0 STAGE=OK VALID=5 RETRIES=0
POWER_SELF_TEST RESULT=FAIL RC=-11 STAGE=CHECK VALID=0 RETRIES=2
```

`VALID` 为当前窗口内连续合格的组数。`RETRIES` 只统计完整样本的状态冲突复测，不包含 USB 在场状态变化或电压上升引起的重新采样。失败时 `RC` 为负 errno，结合 `STAGE` 和前面的诊断行判断原因。

| STAGE | 含义 |
| --- | --- |
| OK | 五组通过且极差合格 |
| GPIO | 未能初始化蜂窝电源关闭引脚 |
| BUS | I2C30 未就绪 |
| READ | PMIC 通信、ADC 模式、转换超时或寄存器读取失败 |
| CHECK | 电压、温度、充电状态不合格或状态冲突复测后仍存在 |
| SPREAD | 电压下降超限或持续下跌（`-EAGAIN`），或在稳定窗口内未取得五组合格样本（`-ETIMEDOUT`） |

## 判定规则

- 上电后先等 2 秒，再用 5 秒的稳定窗口收集连续 5 组读数，组间等待 100 ms。每组先检查 VSYS（3500～5350 mV），再检查 VBAT（3600～4250 mV）。越界立即结束，未测通道不输出占位值。
- 两路电压各自极差须 ≤100 mV。USB 在场位改变或任一路从窗口最低值上升超过 100 mV 时，丢弃旧窗口和变化当组，等待 500 ms 再采。若从窗口峰值下降超过 100 mV，或五组无回升、至少三次下降且累计下降 ≥50 mV，判定失败。
- 纯电池使用时，USB 缺席、状态 `0x0C` 且 VBUS 低于 3600 mV 时允许残压，无需精确为零。USB 在场且欠压标志与低电压相符时报告 `USB_WEAK`，仍须通过主电源等检查。VBUS ≥5500 mV，或在场且单独报过压时，立即拦截。
- 芯片温度达到停充门限或 110 °C、过热暂停、严重充电故障均拦截。只有单独锁存充电超时（`ERR=0x20`）才允许在复核当前供电、温度和 NTC 冷热状态后继续，不清除故障记录。
- 完整样本出现温度或 USB 状态冲突时，最多复测 2 次，重新累计 5 组。单通道完成事件等待上限 20 ms。读取失败直接结束。
- 构建依赖同级 CAT1 例程的 [启动采样与稳定性判据](../cat1_ppp_websocket/src/ws_supply.h) 和 [PMIC 寄存器与换算](../cat1_ppp_websocket/src/badge_pmic.h)。在线读取复用其 [RTT 采集工具](../cat1_ppp_websocket/tests/capture_rtt.py)。保留相对目录结构，固件不链接 CAT1 会话或供电控制代码。
