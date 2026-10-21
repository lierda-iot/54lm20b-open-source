# LCD FPC to nRF54LM20B

> 2026-10-21 目录更新：dzbj 现为单一手表例程，入口在 `src/`、头文件与对应源码同目录、LVGL 适配在 `src/lvgl_port/`、页面在 `src/ui/`、资源在 `assets/`。sQSPI 已移至同级 `sqspi` 例程；LCD 公共测试位于仓库 `component/driver/lcd/tests/`，UI 测试位于 `tests/dzbj/trial_ui/`。以下旧目录和模式切换描述属于历史记录，当前用法以 dzbj 的 README.rst 为准。


The LCD and touch module is powered permanently from 3.3 V. There is no
software-controlled LDO connection in this project.

| FPC pin | Signal | Connect to this project |
| ---: | --- | --- |
| 1 | VCC | Permanent 3.3 V |
| 2 | VDD_EXT | Permanent 3.3 V |
| 3 | IIC_SCL | P1.15, I2C22 SCL |
| 4 | IIC_SDA | P1.14, I2C22 SDA |
| 5 | TP_RST | P1.11, active-low output |
| 6 | TP_INT | P1.10, falling-edge input |
| 7 | GND | Common ground |
| 8 | LCD_RST | P2.7, active-low output; initial level is high |
| 9 | LCD_CS1 | P2.5, `SDP_MSPI_CS0`, active low |
| 10 | LCD_CS2 | Do not connect to P2.5; leave unconnected unless the module documentation requires an inactive level |
| 11 | LCD_BL_CTL | P3.4, PWM21 channel 0 |
| 12 | GND | Common ground |
| 13 | LCD_TE | Not used by this project; leave unconnected |
| 14 | GND | Common ground |
| 15 | LCD_CLK | P2.1, `SDP_MSPI_SCK` |
| 16 | GND | Common ground |
| 17 | LCD_D3 | P2.0, `SDP_MSPI_DQ3` |
| 18 | LCD_D2 | P2.3, `SDP_MSPI_DQ2` |
| 19 | LCD_D1 | P2.4, `SDP_MSPI_DQ1` |
| 20 | LCD_D0 | P2.2, `SDP_MSPI_DQ0` |

The firmware initializes `LCD_RST` high, drives it low for reset, then
releases it high before sending LCD commands.
