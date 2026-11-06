# 外部 64 Mbit Flash 读写测试

将 `prj.conf` 中当前的模式选项替换为 `CONFIG_CODEC_DEMO_FLASH_TEST_ONLY=y` 可执行此测试，
上电不会录音或回放。目的为验证后续存储歌曲所需的
Flash 擦除、写入、读回及断电保持。歌曲上传与播放使用独立模式，见
[PCM 上传](pcm_upload.md) 和 [Flash 播放](flash_playback.md)，当前不使用文件系统。

## 配置与接线

根据 NCS v3.4.0 自带的
`nrf/samples/zephyr/drivers/spi_flash/boards/nrf54l_sqspi.dtsi`
启用 sQSPI，并沿用 SDK 的 MX25R6435F 参数、JEDEC ID `c2 28 17`、
64 Mbit（8388608 字节）容量、8 MHz 和 Quad 1-4-4 模式。
64 Mbit 容量由用户确认，完整型号仍以实物和 JEDEC ID 为准；相同容量不代表
不同厂商的 Quad Enable、SFDP 和休眠参数兼容。驱动遇到 ID 不匹配会拒绝初始化，
需按实物修改配置，不能直接删除 ID 校验绕过。

开发板 Board Configurator 的 **External memory 必须启用并点击 Write config 保存**。
板载模拟开关决定 P2.00～P2.05 连接 Flash 还是 P4/P17 排针，仅启用 DTS 不会设置板控路由。
用户当前 SB23 断开、SB24 短接，表示 Flash 由 VDD:nRF 供电，这也是手册支持的配置。
用户后续已反馈能读到 `c2 28 17` 和 8388608 字节容量；未保存完整后续日志，
仍不能仅凭容量行将擦写/断电保持记录为通过。

板级原始 `mx25r64` 挂在普通 SPI00 下且禁用，不能只修改其 `status` 达成 sQSPI。
应用 overlay 引入本地 `boards/codec_flash.dtsi`，按 SDK 示例将 Flash 重新挂到
sQSPI，关闭占用相同引脚的 SPI00；未修改 SDK 安装目录。

| 信号 | LM20B 引脚 |
| --- | --- |
| SCK | P2.01 |
| CS0 | P2.05 |
| DQ0 | P2.02 |
| DQ1 | P2.04 |
| DQ2 | P2.03 |
| DQ3 | P2.00 |

引脚与原 LCD sQSPI 例程一致。本固件不初始化 LCD；若 LCD 与 Flash 同时接线，
不能让两颗器件共用同一个片选。外设板 Flash 的 K201 开关按原理图置于 QSPI 模式
（关闭 SPI 上拉开关）；若用的是开发板自身 Flash，则按该板实际电路连接。

sQSPI 使用 FLPR 和 `0x2007C000` 起的 16 KiB RAM 区域；应用可用 SRAM 上限
显式限制在该区域之前，避免应用缓存与软外设固件重叠。

## 测试范围与流程

设备树固定分区 `codec_flash_test` 专用于测试：

```text
外部 Flash 0x000000～0x7FEFFF：本测试不读写
外部 Flash 0x7FF000～0x7FFFFF：4 KiB 测试区，每次启动都会擦除并重写
```

后续歌曲布局需避开此测试区。当前不做整片擦除，不代表已经验证全部 8 MiB 空间。

上电仅执行一次：

1. 检查设备就绪，读取实际 JEDEC ID、驱动容量和测试分区边界/擦除布局。
   容量接口返回的是驱动几何信息，不是全容量实测结果。
2. 擦除前读取测试区，判断上次保存的完整测试图案是否仍一致。
3. 擦除整个 4 KiB 测试区，并检查全部字节是否为 `0xFF`。
4. 每次写 256 字节，连续写入 16 页，总计 4096 字节。
   数据包含版本标识和随地址变化的图案，避免只测试重复的全零数据。
5. 每次读 256 字节，逐字节比较全部 4096 字节，输出 CRC32 和耗时。
6. 保留写入结果，提示复位/断电重启验证数据保持。任一步失败即停止。

首次测试没有匹配的旧图案属于正常现象。复位后的旧图案校验验证跨启动保持；
真正断电再上电后通过，才能记录为通过断电保持测试。

## 构建、烧录与日志

```bash
cd examples/nrf54LM20B/demo/codec
./build.sh
./download.sh
```

正常日志应包含以下内容，耗时及 CRC 以实际输出为准：

```text
[FLASH] sQSPI test, expected MX25R6435F, 64 Mbit / 8 MiB
JEDEC ID: c2 28 17
Driver capacity: 8388608 bytes
Test range: 0x007ff000..0x007fffff (4096 bytes); only this range is erased
No matching previous pattern (first run or different data)
[FLASH] Erase starts
[FLASH] Erase + all-0xff verification: PASS (... ms)
[FLASH] Write starts: 4096 bytes in 256-byte chunks
[FLASH] Write finished (... ms)
[FLASH] Readback byte comparison: PASS, CRC32=0x5eedf7fa (... ms)
[FLASH] TEST PASS; reset/power cycle to check retained data before erase
```

再次启动时应先出现：

```text
[FLASH] Previous pattern retained: PASS, CRC32=...
```

若初始化失败，请保留从上电开始的全部日志，包括测试提示之前的
`flash_mspi_nor`、`mspi_sqspi` 错误；尤其关注实际读取的 JEDEC ID、超时及 ID mismatch。

### JEDEC ID 全 FF 的诊断

本轮全 FF 的实际日志、板控路由遗漏、识别恢复及判断边界统一记录于
[工程记忆文件](../../dzbj/docs/project_memory.md) 第 17.9～17.10 节。
以下说明失败后诊断的使用方式，不将诊断命令成功视为器件正常响应。

设备未就绪/打开分区返回 ENODEV 时，程序增加失败后的诊断：

1. 等待 1 秒，恢复 sQSPI 控制器电源，按单线、SPI mode 0、1 MHz 配置总线。
2. 每隔 1 秒发送 `0x9F`，读取 3 字节 ID，共 3 次。
3. 单独发送 `0xAB` 尝试退出标准 SPI NOR 深度休眠，等待 1 ms，再读取一次 ID。
4. 释放通道/电源引用并结束；即使诊断读到有效 ID，也不会绕过失败的 Flash 驱动继续擦写。
   若传输失败则结束该诊断的后续命令。

示例输出：

```text
[PROBE] Read-only SPI mode 0, 1 MHz; no erase/write
[PROBE] RDID attempt 1: ff ff ff
[PROBE] RDID attempt 2: ff ff ff
[PROBE] RDID attempt 3: ff ff ff
[PROBE] RDID after 0xAB wake: ff ff ff
```

抓取 P2.05/CS、P2.01/SCK、P2.02/MOSI、P2.04/MISO，按 SPI mode 0、MSB first 解码。
一次 RDID 应在同一次 CS 拉低期间发送 8 位 `0x9F`，随后接收 24 位 ID，共 32 个时钟。
在 Flash 引脚端检查 CS、命令和返回数据，才能区分控制端输出与实际器件响应。
若延迟/低速后或 0xAB 后读到有效 ID，可分别继续验证启动时序/总线时序或休眠状态；
这些诊断结果本身不等于 Quad 读写测试通过。

## 代码入口与 API

- `src/codec_flash_test.c`：测试流程、图案生成、读回比较和 CRC。
- `src/demo_codec.c`：由 `CONFIG_CODEC_DEMO_FLASH_TEST_ONLY` 选择本测试或原录音流程。
- `boards/codec_flash.dtsi`：sQSPI、Flash 参数及测试分区。
- `prj.conf`：Flash、MSPI、CRC、设备电源管理配置。

测试通过后，应用仍通过标准 Flash API 读写，不需要自己发送 NOR 指令：

```c
/* area 为已经打开的测试分区；offset 为相对分区起点的偏移。 */
flash_area_erase(area, 0, 4096);
flash_area_write(area, offset, write_buffer, length);
flash_area_read(area, offset, read_buffer, length);
```

实际代码逐项检查返回值。NOR 写入前按擦除边界擦除，驱动处理页编程；
读取不需要擦除。`flash_area_*` 将相对偏移转换为设备偏移，并检查分区边界。

## 验证状态（2026-11-06）

- 本机 NCS v3.4.0 / Zephyr 4.4.0、nRF54LM20B 默认 Flash 模式编译链接通过。
  启用失败后诊断的固件大小以构建日志为准，应用 RAM 区域 496 KiB。
- 临时主机模拟 17 种场景通过，包括首次读写、旧图案保持、擦除/写入/读取失败、
  读回数据损坏、容量/布局不符、设备未就绪等；使用地址及未定义行为检查。
  另检查了诊断命令序列、无擦写行为及电源引用/通道释放，包括恢复失败、配置失败和传输超时。
- 用户原固件读取 JEDEC ID 全 FF；新增诊断固件尚未由助手烧录，实机诊断、Quad 通信、
  擦写、读回与断电保持仍待上板验证。
