# BADGE Flash MP3 音乐播放器

例程位置：`examples/L-BT05M2A0-N-BADGE/demo/music_player`。
保留参考图的 360×360 圆形界面与空白封面，加入 USB 导入、外部 Flash 分块读取、
libmad 解码和 ES8375 播放。当前是 Always Online 单曲演示，使用已在录音机实板验证过的
**8 kHz 单声道 / 16-bit PCM / 4.096 MHz MCLK**；MP3 在电脑端转为 32 kbps。
8 kHz 会降低音乐带宽与音质，本阶段用于走通存储和播放流程。

中间按钮开始播放，再按停止；停止后再次开始从头播放。当前只有一首歌，上一首和下一首
都重新播放此曲。播放到末尾自动停止，时间与进度随播放更新，总时长通过扫描 MP3 帧计算。
进度条暂不支持拖动，暂未实现暂停续播和 ID3 内容展示。歌名 `Always Online`、歌手 `林俊杰`
是本演示固定文字，导入其他歌曲也不会改变这两个字段；封面始终为空。
未导入完整歌曲时显示“待导入”，播放按钮不可用。

## 编译和下载

在仓库根目录执行：

```bash
./examples/L-BT05M2A0-N-BADGE/demo/music_player/build.sh
./examples/L-BT05M2A0-N-BADGE/demo/music_player/download.sh --dry-run
# 确认连接目标板后烧录固件：
./examples/L-BT05M2A0-N-BADGE/demo/music_player/download.sh
```

默认 NCS v3.4.0，板型 `nrf54lm20dk/nrf54lm20b/cpuapp`，复用
`tools/build/environment.sh`。可覆盖 `VENV_DIR`、`NCS_BASE`、`TOOLCHAIN_BASE`、`BUILD_DIR`、`BOARD`。
默认镜像：`gccout/badge_music_player/v3.4.0/build/zephyr/zephyr.hex`。
歌曲不包含在 HEX 中，烧录后另行通过原生 USB CDC 导入。显示初始化与电源准备复用
[公共 LCD 板级代码](../lcd/src/lcd_board.c)。麦克风 LDO2 不需要启用。

## 准备本地歌曲

参考提交 `47c04e37c6c13b0bfceff3197bd9ba4b77ad5c3c` 的 libmad 使用流程。
原始 Always Online 文件由使用者本地提供，不放入源码或固件。当前本机原文件约 9 MB，
超过外部 Flash 容量。电脑需已安装 ffmpeg（含 libmp3lame），在仓库根目录执行：

```bash
python3 examples/L-BT05M2A0-N-BADGE/demo/music_player/tools/prepare_song.py \
  '/home/rogen/zephyrproject/Music/Always Online.mp3'
```

默认输出 `gccout/badge_music_player/media/always_online_8k.mp3`，可用 `--output` 指定其他位置。
源文件不变；输出去除图片、ID3 和 Xing 标签，采用 8 kHz 单声道 32 kbps MP3。
本机生成结果为 **900864 字节 / 225.216 秒**，约 3 分 45 秒，包含编码器帧填充。
这不是精确去除编码延迟的无缝播放实现。

## 导入外部 Flash

此独立例程占用 U3 P25Q32SL 的**全部 4 MiB**，与录音机的原始分区重叠，不能共存。
上电只读取和校验，不格式化。空白、旧录音格式或损坏的元数据都会要求显式清空确认。
导入器通过原生 USB **CON1 的 CDC ACM** 通信；使用单独的 USB 转串口接 UART 无法导入。
电脑运行该工具的 Python 环境需已有 `pyserial`；先关闭占用同一端口的串口监视器。
`/dev/ttyACM0` 需换成实际设备端口。

只查询，不写入：

```bash
python3 examples/L-BT05M2A0-N-BADGE/demo/music_player/tools/upload_mp3.py \
  --port /dev/ttyACM0 --info
```

**下面命令中的 `--erase-existing-data` 表示确认永久清空整块 Flash，包括所有旧录音。**
确认旧数据可丢弃后，首次导入使用：

```bash
python3 examples/L-BT05M2A0-N-BADGE/demo/music_player/tools/upload_mp3.py \
  --port /dev/ttyACM0 \
  --file gccout/badge_music_player/media/always_online_8k.mp3 \
  --erase-existing-data
```

首次清空可能较慢，界面显示导入进度。完成后工具显示 `song committed`，屏幕显示歌手与时长。
触摸中间按钮播放，或单独发送：

```bash
python3 examples/L-BT05M2A0-N-BADGE/demo/music_player/tools/upload_mp3.py \
  --port /dev/ttyACM0 --play
```

以后替换本例程已经拥有的歌曲，省略 `--erase-existing-data`，只擦除元数据和新歌曲用到的扇区。
`--file ... --play` 支持导入后立即播放；`--stop` 停止播放。
替换单曲会先使旧歌曲无效，中途断电不能恢复旧曲；再次导入可恢复。
上传中断后的数据不会显示为完整歌曲，设备在 30 秒无上传活动后取消会话。
若连元数据也未写完整，下一次仍需明确清空确认。

## 数据和播放流程

Flash 地址均相对本例程分区起点：

| 范围 | 内容 |
| --- | --- |
| `0x000000–0x000FFF` | 元数据扇区；前 64 字节为 MUS1 头 |
| `0x001000–0x3FFFFF` | MP3 压缩字节，最大 4190208 字节 |

元数据记录格式版本、采样率、声道、歌曲长度、全曲 CRC32 和样本数。
头部前 56 字节有独立 CRC；偏移 60 的提交标记最后写入。
导入协议使用 `MMP3` 帧头、版本、命令、序号、长度及 CRC32；每包最多 512 字节音乐数据。
设备逐块写入并回读比较，最后重新读取 Flash 校验整曲 CRC，扫描帧边界确认 8 kHz 单声道
并核对样本数，全部通过才写提交标记。丢失应答后重试相同包不会重复擦写或推进游标。
整曲 CRC 证明传输一致性；MP3 频谱内容由 libmad 在播放时进一步检查。

上电发现已提交歌曲后先重新校验 CRC 和帧结构，再使能播放。
播放时从 Flash 读取约 **4 KiB** 压缩数据，保留跨块未完成的 MP3 帧，libmad 每次输出一帧
单声道 LE16 PCM；复制到两个 I2S 槽位，以 **1024 字节**块交给 Codec。
文件末尾补 libmad guard 字节并等待输出队列排空；停止或切歌时丢弃旧队列并关闭 Codec。
整首歌曲和整首 PCM 都不会驻留 RAM。
Flash、解码器和 Codec 由同一个后台线程串行操作，USB 和 UI 通过命令队列请求操作，
导入不会与播放同时访问存储；UI 线程不执行擦写或解码。

硬件接线见 [audio_hardware.overlay](boards/audio_hardware.overlay)：Flash 使用 SPI20
（SCK P3.03、MOSI P3.04、MISO P3.01、CS P3.05，8 MHz），Codec 使用 I2C21 和 TDM。
播放音量通过 `CONFIG_MUSIC_PLAYER_VOLUME` 调整，默认 100%。

## 供电和验证

播放测试时请接入电池。实板曾出现仅 USB 供电时出声约 1 秒后串口断开，
接入电池后恢复正常，表明故障与供电条件有关；具体电源压降位置尚未测量。

已通过 NCS v3.4.0 目标编译和下载 `--dry-run`。
用户已在实板完成歌曲导入，并确认接入电池后可以播放；长时间连续播放尚待验证。

## 代码位置

| 文件 | 用途 |
| --- | --- |
| [music_player_store.c](src/music_player_store.c) | 容器头、擦写、分块回读、CRC 和最后提交 |
| [music_player_mp3.c](src/music_player_mp3.c) | 帧扫描、ID3/APE 范围跳过、libmad 分块解码 |
| [music_player_service.c](src/music_player_service.c) | Flash/Codec 后台所有者、播放队列与状态 |
| [music_player_usb.c](src/music_player_usb.c) | 原生 USB 包解析、CRC、序号和重试应答 |
| [upload_mp3.py](tools/upload_mp3.py) | 电脑端查询、确认清空、导入和播放控制 |
| [prepare_song.py](tools/prepare_song.py) | 将本地歌曲转为本例程支持的 MP3 |
| [music_player_ui.c](src/music_player_ui.c) | 原布局、播放/停止/切歌按钮和动态时间进度 |
| [music_player.c](src/music_player.c) | 显示、触摸、服务初始化与 LVGL 调度 |
| [assets/fonts](assets/fonts/SOURCE.md) | 字体来源、许可和再生成方法 |

libmad 保留 [GPL-2.0-or-later](../../../../component/thirdparty/mp3/libmad-0.15.1b/COPYING)，
解码适配层沿用该许可；ES8375 的来源与许可见 [ES8375_SOURCE.md](../../../../component/driver/codec/ES8375_SOURCE.md)。
