# L-BT05M2A0-N-BADGE-1：LM20B 外设与引脚连接

依据同目录 [L-BT05M2A0-N-BADGE-1_V01.pdf](L-BT05M2A0-N-BADGE-1_V01.pdf) 整理，核对日期：2026-12-02。页码使用 PDF 页序，共 6 页。

本文记录原理图连接，不代表驱动已实现或硬件已验证。`P1.01` 等表示 LM20B GPIO 编号；球位及外设引脚编号按图中符号记录。该板接线与当前 DK 例程不同，不能直接沿用现有 overlay。PDF 未标明 LCD、触摸控制器型号，不能仅凭接口认定是 GC9B72、BL6178。

## 1. LCD 与背光

来源：第 3、6 页。

| 信号 | LM20B 引脚 | 连接位置 |
| --- | --- | --- |
| LCD_CLK | P2.01 | CON4-3，SCL |
| LCD_CS | P2.05 | CON4-4，CS |
| LCD_D0 | P2.02 | CON4-5 |
| LCD_D1 | P2.04 | CON4-6 |
| LCD_D2 | P2.03 | CON4-7 |
| LCD_D3 | P2.00 | CON4-8 |
| LCD_RST | P1.01 | CON4-10，RESET |
| LCD_LED | P1.24 | Q1 栅极，控制背光 PWM |
| LCD_TE | 未连接 | CON4-2 标记为不连接 |

背光正极为 CON4-23，接 `VDD_LCD_2V9`；负极为 CON4-22，经 R53、Q1 接地。新版原理图中 R53 标注为 0Ω。

## 2. 触摸接口

来源：第 3、6 页。

| 信号 | LM20B 引脚 | 连接位置 |
| --- | --- | --- |
| TPAD_SDA | P1.11 | CON4-15 |
| TPAD_SCL | P1.13 | CON4-16 |
| TPAD_INT | P1.22 | CON4-14 |
| TPAD_RST | P1.31 | CON4-17 |

SDA、SCL 分别通过 R49、R50 的 4.7kΩ 电阻上拉至 `VDD_LCD_1V8`。触摸电源 CON4-18 接 `VDD_LCD_2V9`。

## 3. 音频 Codec：ES8375（U2）

来源：第 1、3 页。

| 信号 | LM20B 引脚 | ES8375 引脚 |
| --- | --- | --- |
| CODEC_SDA | P1.02 | 18，CDATA |
| CODEC_SCL | P1.07 | 19，CCLK |
| CODEC_MCLK | P1.03 | 20，MCLK |
| CODEC_BCLK | P1.04 | 4，SCLK |
| CODEC_LRCK | P1.00 | 6，LRCK |
| CODEC_DIN | P1.06 | 7，DSDIN；LM20B 输出音频 |
| CODEC_DOUT | P1.05 | 5，ASDOUT；LM20B 输入音频 |

原理图标注 I²C 地址为 `0x18`。

麦克风 `MSM381ACT001（U1）`连接 Codec 模拟输入；扬声器连接 Codec 的 `SPKP/SPKN`，两者均没有直接连接 LM20B GPIO。Codec 的 3.1V 电源使能见第 8 节。
用户确认实装扬声器规格为 **8 Ω、额定 0.5 W**；该规格为实装补充信息，并非原理图标注。按电阻近似，额定功率对应约 2.0 V RMS 的音频电压。
麦克风电源 `VDD_MIC_1V8` 来自 nPM1300 的 LDO2（U11 A5，网络 `VOUT_MIC_1V8`，测试点 TP12），需配置为 1.8V 的 LDO 模式并启用；与 Codec 的 3.1V 使能独立。

## 4. 加速度计：DA228EC（U4）

来源：第 1、3 页。

| 信号 | LM20B 引脚 | DA228EC 引脚 |
| --- | --- | --- |
| Gsensor_SDA | P1.02 | 2，SDA |
| Gsensor_SCL | P1.07 | 12，SCL |
| Gsensor_INT | P1.20 | 5，INT |

原理图标注 I²C 地址为 `0x27`。它与 ES8375 共用 P1.02/P1.07 这条 I²C 总线，不应配置成两个独立控制器分别占用相同引脚。

## 5. 外部 Flash：P25Q32SL-UXH-IR（U3）

来源：第 1、3 页。

| 信号 | LM20B 引脚 | Flash 引脚 |
| --- | --- | --- |
| FLASH_CS | P3.05 | 1，CS |
| FLASH_SCLK | P3.03 | 6，SCLK |
| FLASH_MOSI | P3.04 | 5，SI |
| FLASH_MISO | P3.01 | 2，SO，经 R16 33Ω |

这是普通四线 SPI 接法。WP、HOLD 分别上拉至电源，没有连接 LM20B 数据引脚，不能按现有接线配置为 Quad SPI。供电为 1.8V。

## 6. 蜂窝模组：nRF93M1（U9）

来源：第 3、4 页。下表中的 TXD、RXD、RTS、CTS 按模组端命名。

| 模组信号 | LM20B 引脚 | 模组引脚 | LM20B 侧用途 |
| --- | --- | --- | --- |
| UART1_TXD | P1.25 | 18，经 R33 | UART RX |
| UART1_RXD | P1.26 | 17，经 R32 | UART TX |
| UART1_RTS | P1.27 | 22 | UART CTS |
| UART1_CTS | P1.28 | 23 | UART RTS |
| UART1_DTR | P1.15 | 19 | 控制输出 |
| UART1_RI | P1.16 | 20 | 状态输入 |
| POWERKEY | P0.08 | 7 | 开关机控制 |

- 模组供电使能由 P0.04 控制。
- 模组 `nRESET（15脚）`接网络 `nRF93_nRESET`，并引出 TP6；LM20B 的复位网络为 `nRESET`，新版图中未见两者相连，也未见 LM20B GPIO 控制模组复位。
- SIM 卡及可选 eSIM 接在 nRF93M1 上，由模组管理，没有直接连接 LM20B。
- 图中模组 UART0、UART2、USB 等接口未连接至 LM20B；模组 USB_VBUS、USB_DN、USB_DP 分别引出 TP18、TP19、TP20。
- 模组 82 脚引出 TP15，网络名为 `nRF93_BOOT`、测试点标注为 `BOOT`；该脚在 U9C 符号中的名称仍为 `RESERVED`。测试点详见第 11 节。

## 7. GNSS：C1161W（U7）

来源：第 2、3 页。按 GNSS 端信号名称判断方向。

| 信号 | LM20B 引脚 | GNSS 引脚 | LM20B 侧用途 |
| --- | --- | --- | --- |
| UART0_TXD / GNSS_TXD | P1.29 | E5，经 R23 | UART RX |
| UART0_RXD / GNSS_RXD | P1.30 | E4，经 R24 | UART TX |

GNSS 的 RESETN、UART1 等未连接 LM20B；`PPS/CFG_EN` 接上拉电阻，没有接入 MCU。GNSS 的晶振、TCXO、LNA 和天线电路也由 GNSS 电路自身连接。

## 8. 电源管理与电源使能

来源：第 3、5 页。

| 外设 | 信号 | LM20B 引脚 | 外设连接 |
| --- | --- | --- | --- |
| nPM1300，U11 | PMIC_SCL | P0.06 | E3，SCL |
| nPM1300，U11 | PMIC_SDA | P0.07 | E5，SDA |
| nPM1300，U11 | PMIC_GPIO | P0.03 | D6，GPIO0 |
| SGM62110AS，U12 | PM_nRF93_EN | P0.04 | A1，EN；控制模组约 3.85V 电源 |
| 3.1V LDO，U13 | PM_CODEC_EN | P1.19 | 6，EN；控制 Codec 模拟电源 |

侧键 K1 接 nPM1300 的 SHPHLD，不是直接连接 LM20B 的 GPIO。电池 NTC、Type-C CC1/CC2 也连接 nPM1300；PMIC 的 LED0～LED2 在图中未连接。

## 9. USB、SWD、复位及射频

来源：第 3、6 页。

| 功能 | LM20B 专用引脚／球位 | 外部连接 |
| --- | --- | --- |
| USB D+ | H7，D+ | CON1 A6、B6 |
| USB D− | H6，D− | CON1 A7、B7 |
| SWDCLK | D5 | CON1 A8，同时引出 TP7 |
| SWDIO | E4 | CON1 B8，同时引出 TP8 |
| nRESET | E2 | `nRESET` 网络及 TP5（标注 nRST）；与模组 `nRF93_nRESET` 分开 |
| 射频 ANT | C1 | 匹配网络及 ANT3 |
| 32MHz 晶振 | A2/XC1、A1/XC2 | X3 |

SWD 通过 Type-C 的 A8/B8 引出，并不是 USB 数据线上的调试协议；USB D+/D− 使用独立连线。

图中 P1.14、P1.21 只标出网络，没有连接上述外设。

## 10. 与现有 DK 例程的接线差异

对照文件：`examples/nrf54LM20B/demo/dzbj/boards/nrf54lm20dk_nrf54lm20b_cpuapp.overlay`。本表记录整理时的源码，不会自动随 overlay 更新。

| 项目 | 当前 DK 例程 | 本 PDF |
| --- | --- | --- |
| LCD_RST | P2.07 | P1.01 |
| 背光 PWM | P3.04 | P1.24 |
| 触摸 SDA | P1.14 | P1.11 |
| 触摸 SCL | P1.15 | P1.13 |
| 触摸 RST | P1.11 | P1.31 |
| 触摸 INT | P1.10 | P1.22 |

本图 LM20B 的主供电为 1.8V；LCD 的接口电源为 1.8V，面板及触摸电源接 2.9V。虽然 CON4-19 写着 `VCC3.3V`，实际连线是 `VDD_LCD_2V9`。后续移植需按本板重新核对供电、pinctrl、复位、背光和触摸连接。

## 11. 测试点与调试连接

来源：第 1、3、4、5 页。以下记录新版图中的 TP1～TP20；“图中标注”沿用原理图文字，电源、模拟音频及射频测试点不属于可配置的 LM20B GPIO。

| 测试点 | 图中标注 | 连接与用途 |
| --- | --- | --- |
| TP1 | MICP | 麦克风 U1-4（OUT）所在的 MIC_P 支路 |
| TP2 | SPK_N | Codec U2-8，SPKN 扬声器负端 |
| TP3 | SPK_P | Codec U2-10，SPKP 扬声器正端 |
| TP4 | MICN | MIC_N 支路；经 R8（0Ω）连接 Codec 模拟输入支路 |
| TP5 | nRST | LM20B E2，`nRESET` 网络 |
| TP6 | 未另标用途 | nRF93M1-15，`nRF93_nRESET` 网络 |
| TP7 | CLK | LM20B D5，SWDCLK；同时接 CON1-A8 |
| TP8 | DIO | LM20B E4，SWDIO；同时接 CON1-B8 |
| TP9 | 1V8 | nPM1300 的 `VOUT_1V8` 电源 |
| TP10 | 2V9 | nPM1300 的 `VOUT_2V9` 电源 |
| TP11 | 1V8_1 | `VOUT_BCK_1V8`，GNSS 备份电源支路 |
| TP12 | 1V8_2 | `VOUT_MIC_1V8`，麦克风电源支路 |
| TP13 | 3V1 | U13 输出的 `VOUT_3V1`，Codec 3.1V 电源 |
| TP14 | 3V8 | U12 输出的 `VOUT_3V8`，蜂窝模组约 3.85V 电源 |
| TP15 | BOOT | nRF93M1-82，`nRF93_BOOT` 网络；符号引脚名称为 RESERVED |
| TP16 | GND | 射频测试点旁的地参考 |
| TP17 | BLE_TEST | ANT3 所在的射频节点，经 C48（220pF）连接匹配网络 |
| TP18 | nRF93_VBUS | nRF93M1-61，USB_VBUS |
| TP19 | nRF93_DN | nRF93M1-60，USB_DN，网络标注 `93_D_N` |
| TP20 | nRF93_DP | nRF93M1-59，USB_DP，网络标注 `93_D_P` |

TP18～TP20 属于蜂窝模组的 USB 接口，与 CON1 连接的 LM20B USB 接口分开；TP15 未连接 LM20B GPIO。TP5 与 TP6 分别对应两个器件的复位网络，不能按共用复位处理。
