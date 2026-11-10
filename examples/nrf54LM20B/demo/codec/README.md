# nRF54LM20B ES8311 音频例程

本例程支持板载麦克风录音/RAM 回放、外部 sQSPI Flash 读写自检、
通过 UART20 上传 PCM/MP3，以及从 Flash 分块读取、解码歌曲并播放。
实际 Codec 为 **ES8311**，外部 Flash 为 **MX25R6435F、64 Mbit（8 MiB）**。

当前 `prj.conf` 选择 **Flash 歌曲播放模式**，播放音量 **80%**，
UART20 为 **921600、8N1、无流控**。上电校验歌曲并播放一次，复位可重新播放。
上传工具默认值仍为 115200，当前配置上传或查询需显式指定 `--baud 921600`。
切换上传/播放目前需要修改模式选项，重新编译烧录；没有运行时菜单。

## 1. 硬件连接和板控设置

### Codec 与耳机

| 信号 | LM20B 引脚 | 说明 |
| --- | --- | --- |
| I2C SDA | P1.02 | 接 ES8311 CDATA，7 位地址 `0x18` |
| I2C SCL | P1.07 | 接 ES8311 CCLK |
| MCLK | P1.03 | 4.096 MHz |
| BCLK | P1.04 | 当前格式为 512 kHz |
| LRCK | P1.00 | 16 kHz |
| MCU 音频发送 | P1.06 | → ES8311 DSDIN（9 脚）；外设板网名 `CODEC_I2S_DOUT` |
| MCU 音频接收 | P1.05 | ← ES8311 ASDOUT（7 脚）；外设板网名 `CODEC_I2S_DIN` |
| Codec 电源使能 | P1.19 | 保留板级固定 regulator 配置；按实际供电电路连接 |
| UART20 TX / RX | P1.16 / P1.17 | 沿用此前查看日志的串口 |

耳机插 **J102**，**P105 的 2—3 短接**，插头完全插入。
本外设板 J102 左右声道接同一单声道输出；J102 的 MIC 触点接 AGND，不能采集耳麦麦克风。
MCU 与外设板共地，Codec 模拟和数字供电按原理图连接。

录音使用板载 **MIC101** 时，跳帽为：

| 跳帽 | 短接编号 | 本次调试照片方向 |
| --- | --- | --- |
| P101 | 2—3 | 中间—右边，选择 VCC_3V3 给麦克风偏置供电 |
| P102 | 1—2 | 左边—中间，接通麦克风正端输入 |
| P103 | 2—3 | 中间—右边，接通麦克风负端输入 |

改变板子朝向后以编号和原理图为准。原理图见
[外设板原理图第 3 页](../../../../docs/ES8311/LSDWNTT-ADP-A4-01_V02.pdf)。

### 开发板外部 Flash

**在 nRF Connect for Desktop → Board Configurator 中启用 External memory，并点击
Write config 保存。**板载模拟开关决定 P2.00～P2.05 连接板载 Flash 还是 P4/P17 排针，
只启用 DTS 不能替代板控配置。使用板载 Flash 时不同时将这组引脚用于外接 LCD。

| Flash 信号 | LM20B 引脚 |
| --- | --- |
| CLK | P2.01 |
| CS | P2.05 |
| DQ0 / DQ1 | P2.02 / P2.04 |
| DQ2 / DQ3 | P2.03 / P2.00 |

本次开发板 **SB23 断开、SB24 短接**，Flash 由 **VDD:nRF** 供电，是手册支持的配置。
默认焊桥组合则为 SB23 短接、SB24 断开，由 VDD:IO 供电；不要同时短接两路。
Flash VCC 应与选定电源域一致。预期 JEDEC ID 为 **`c2 28 17`**。

## 2. 选择运行模式

在 `prj.conf` 中只保留以下四个模式中的一个为 `y`，其他删除或注释：

| 选项 | 上电行为 |
| --- | --- |
| `CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y` | 当前模式：校验 Flash 歌曲，播放一次 |
| `CONFIG_CODEC_DEMO_PCM_UPLOAD=y` | 等待电脑通过 UART20 上传歌曲 |
| `CONFIG_CODEC_DEMO_RECORD_PLAYBACK=y` | 录音到 RAM，再回放一次 |
| `CONFIG_CODEC_DEMO_FLASH_TEST_ONLY=y` | 擦除、写入并校验 Flash 末尾 4 KiB |

例如上传歌曲时，将当前播放模式注释并启用上传：

```ini
# CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y
CONFIG_CODEC_DEMO_PCM_UPLOAD=y
```

播放模式不运行串口上传协议；在该模式下运行上传工具会超时。

## 3. 编译和烧录

在已配置好的 NCS/工具链环境中执行：

```bash
cd /home/rogen/zephyrproject/open_sdk/examples/nrf54LM20B/demo/codec
./build.sh
./download.sh
```

默认构建目录为 `gccout/demo_codec/v3.4.0/build`，固件为其中的 `zephyr/zephyr.hex`。
脚本支持已有的 `NCS_VERSION`、`NCS_BASE`、`TOOLCHAIN_BASE`、`VENV_DIR`、`BUILD_DIR`
环境变量。需要干净编译时用 `PRISTINE=always ./build.sh`。
未连接开发板时可用 `./download.sh --dry-run` 查看烧录命令。

正常烧录当前内部固件不需要擦除外部 Flash 中已上传的歌曲；不要另行执行外部存储擦除。
保持 Board Configurator 的 External memory 设置。日志查看器波特率也要设为 **921600**。

## 4. 用 FFmpeg 转换歌曲

支持两种文件：**16000 Hz、16 位有符号小端、单声道、无文件头 PCM**，
或 **16000 Hz 单声道 MP3**。MP3 在开发板上通过 libmad 解码为 PCM 后输出。
原始 44.1/48 kHz 或双声道 MP3 需要先转换；MP4 需要提取音轨并转码。

在 WSL Ubuntu 中安装并验证 FFmpeg：

```bash
sudo apt update
sudo apt install ffmpeg
ffmpeg -version
```

### MP3 压缩歌曲（推荐本轮上板使用）

先转换 10 秒片段，确认播放后再去掉 `-t 10` 转换整曲：

```bash
cd /home/rogen/zephyrproject/Music
ffmpeg -i "Always Online.mp3" -t 10 \
  -ar 16000 -ac 1 -c:a libmp3lame -b:a 64k "test10s_16k_mono.mp3"
```

该文件仍是压缩 MP3，不是 PCM。64 kbit/s 音频约 8000 字节/秒，
3 分 45 秒约 1.8 MB，另有标签等开销。当前不支持原采样率播放或重采样。
VBR 和实际音质需上板确认；本轮先使用上述 64 kbit/s CBR 参数。

### 原始 PCM（保留原用法）

转换整首 MP3：

```bash
cd /home/rogen/zephyrproject/Music
ffmpeg -i "Always Online.mp3" \
  -ar 16000 -ac 1 -c:a pcm_s16le -f s16le "Always Online.pcm"
```

第一次建议只取 10 秒：

```bash
ffmpeg -i "Always Online.mp3" \
  -t 10 -ar 16000 -ac 1 -c:a pcm_s16le -f s16le "test10s.pcm"
```

MP4 则明确选取第一条音轨：

```bash
ffmpeg -i "歌曲.mp4" -map 0:a:0 -vn \
  -ar 16000 -ac 1 -c:a pcm_s16le -f s16le "music.pcm"
```

没有指定输出绝对路径时，文件生成在执行命令的当前目录。带空格的文件名/完整路径必须加引号。
10 秒 PCM 为 320000 字节，可执行 `stat -c '%n：%s 字节' test10s.pcm` 检查。
整首歌曲需去掉 `-t 10`。3 分 45 秒的当前格式数据约 7200000 字节，可放入歌曲分区。

## 5. 串口上传 PCM / MP3

先选择上传模式，编译烧录。串口日志显示 `PCM/MP3 upload: UART20 ... 921600 ...` 后等待上传。
程序会关闭 UART 日志后端，改为协议应答；此时没有持续日志是正常的。
关闭串口监视器/串口助手，避免占用端口。

### WSL Linux

使用 **系统 Python**，避免 PATH 中的 NCS Python 缺少 pip 或 pyserial：

```bash
sudo apt install python3-serial
/usr/bin/python3 -c "import serial; print(serial.__version__)"
ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null
```

若没有串口节点，先将 USB 串口设备连接到 WSL。端口权限需按发行版设置。
本次实机使用 `/dev/ttyACM1`，实际以本机结果为准：

```bash
cd /home/rogen/zephyrproject/open_sdk/examples/nrf54LM20B/demo/codec

/usr/bin/python3 tools/upload_pcm.py --port /dev/ttyACM1 --baud 921600 --info

# MP3：必须明确指定 --format mp3
/usr/bin/python3 tools/upload_pcm.py \
  --port /dev/ttyACM1 --baud 921600 --format mp3 \
  --file "/home/rogen/zephyrproject/Music/test10s_16k_mono.mp3"

# PCM：默认 --format pcm，沿用原命令
/usr/bin/python3 tools/upload_pcm.py \
  --port /dev/ttyACM1 --baud 921600 \
  --file "/home/rogen/zephyrproject/Music/Always Online.pcm"
```

### Windows

在 Windows Python 环境安装 pyserial，使用 Windows 可访问的脚本和 PCM 路径：

```powershell
py -m pip install pyserial
py tools/upload_pcm.py --port COM5 --baud 921600 --file "D:\Music\Always Online.pcm"
py tools/upload_pcm.py --port COM5 --baud 921600 --format mp3 --file "D:\Music\test10s_16k_mono.mp3"
```

若文件放在 WSL，可先在其目录执行 `explorer.exe .`，复制文件到 Windows，
或使用 `\\wsl.localhost\发行版名\...` 路径。串口号按设备管理器实际值填写。

### 完成标准

工具显示写入/校验进度，直到出现 **`UPLOAD PASS`**。此时已完成逐包写后读回比较、
整首歌曲 Flash 读回 CRC 校验，并提交有效元数据。新上传会替换旧歌曲；
BEGIN 成功后旧歌曲即失效，传输中断后需从头重传，不支持断点续传。
MP3 上传会先查询固件能力，并检查文件头中的音频参数；旧上传固件会被拒绝，
需先烧录新版本上传固件。CRC 覆盖压缩文件原始字节，完整解码有效性由播放端检查。

保持上传固件，断电重启后执行 `--info`，已提交长度应保持。此命令校验元数据，
不重新扫描整首歌曲。慢设备可增加 `--timeout 60`；`--baud` 必须与固件串口配置一致。

## 6. 从 Flash 播放

上传成功后，在 `prj.conf` 恢复：

```ini
CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y
# CONFIG_CODEC_DEMO_PCM_UPLOAD=y
```

重新 `./build.sh`、`./download.sh`。不需要再次上传歌曲，上电会读取已有数据。
以已验证上传的 10 秒文件为例，应看到：

```text
[FLASH] Song: PCM, 320000 bytes, CRC32=0xfccc9434
[FLASH] Song CRC verification: PASS
[PLAY] Playback starts, volume 80%
[PLAY] All 320000 PCM bytes queued; waiting for audio tail
[PLAY] Playback finished; reset to play again
```

播放开始前完整校验歌曲 CRC。两块各 4096 字节的单声道缓存交替读取，
每个样本复制到两个 I2S 时隙；底层发送队列和 DMA 持续发送，不将整首歌曲装入 RAM。
播放结束追加静音并等待尾部发送完成。进度日志表示已排队数据量，实际听音仍需确认。

元数据为 MP3 时自动进入解码路径，无需另选播放模式：4 KiB 输入区保留跨块帧，
libmad 持续解码，每个单声道样本复制到两个 I2S 时隙。MP3 帧之间的不足块数据会保留，
只在歌曲结束时补齐，避免逐帧补零造成断续。开始日志为 `[PLAY] MP3 playback starts`，
结束为 `[PLAY] MP3 playback finished`，并打印解码帧数、恢复错误数、耗时和内存统计。
MP3 进度按解码样本数计算；未处理编码器延时/gapless 信息，时长可略长于输入片段。
操作和日志说明见 [MP3 上传播放](doc/mp3_playback.md)。

## 7. 音量、录音和 Flash 自检

| 配置 | 当前值 | 范围/用途 |
| --- | --- | --- |
| `CONFIG_CODEC_DEMO_VOLUME` | 80 | 播放音量 0～100，所有播放模式使用 |
| `CONFIG_CODEC_DEMO_RECORD_SECONDS` | 3 | RAM 录音时长 1～5 秒 |
| `CONFIG_CODEC_DEMO_MIC_GAIN_DB` | 42 | 录音增益 0～42 dB，步进 6 dB |
| `CONFIG_CODEC_DEMO_PLAYBACK_SLOT` | -1 | RAM 回放自动选 RX 时隙；0/1 强制指定 |

修改配置后需重新编译烧录。录音增益不改变 Flash 歌曲播放音量。
录音模式执行“准备 3 秒 → 丢弃启动 200 ms → 保存指定时长 → 停止并统计 → 回放”，
开始录音、录音结束、开始播放、播放结束均有提示，复位可重测。
ES8311 单声道 ADC 的两个 RX 时隙可能具有相同数据。

Flash 自检模式只擦写最后 4 KiB，读回一致后显示 `[FLASH] TEST PASS`。
断电后再次运行，先检查并提示 `Previous pattern retained: PASS`，再重新擦写测试区。
自检不等于验证了整片容量。

## 8. 存储分区、代码和调试资料

| Flash 地址范围 | 用途 |
| --- | --- |
| `0x000000～0x000FFF` | 歌曲元数据，保存长度、格式、CRC 和提交标记 |
| `0x001000～0x7FEFFF` | PCM 或 MP3 歌曲，最大 **8380416 字节**；PCM 约 **261.89 秒** |
| `0x7FF000～0x7FFFFF` | 4 KiB Flash 自检区，上传和播放不修改 |

存储一首 PCM 或压缩 MP3，没有文件系统；旧 PCM1 元数据继续兼容，MP3 使用 AUD2 元数据。
libmad 为软件 MP3 解码器（GPL v2 或后续版本），源码和许可保留在
`component/thirdparty/mp3/libmad-0.15.1b/`，源码统一在其 `src/` 中。构建和配置从
`component/thirdparty/mp3/` 接入。不支持 AAC。

| 文件 | 作用 |
| --- | --- |
| `src/demo_codec.c` | 模式入口及原录音/RAM 回放 |
| `src/codec_board.c` | Codec 选择和音频格式 |
| `src/pcm_store.c` | 元数据、擦写、受边界约束的读取及 CRC |
| `src/pcm_upload.c` | UART 中断接收、协议及重复包应答 |
| `src/pcm_playback.c` | 双缓存读取、单声道转双时隙、播放控制 |
| `src/mp3_decoder.c` | libmad 流式输入、标签处理、定点转 LE16、统计 |
| `src/mp3_playback.c` | Flash 读取回调、逐帧解码、PCM 拼块及播放控制 |
| `src/codec_flash_test.c` | Flash 自检和初始化失败后只读诊断 |
| `tools/upload_pcm.py` | 电脑端串口上传工具 |
| `boards/codec_flash.dtsi` | sQSPI、Flash 参数及分区 |

详细设计：[录音测试](doc/demo_codec.md)、[PCM 上传协议](doc/pcm_upload.md)、
[Flash 播放](doc/flash_playback.md)、[Flash 自检](doc/flash_test.md)。
移植方案：[MP3 解码器移植计划](doc/mp3_porting_plan.md)。首版已集成，实机上传/听音待确认；
本轮没有建立独立测试程序，功能验证直接在本例程上板进行。
故障现象、原因、证据与待验证项统一见
[工程记忆文件第 17 节](../dzbj/docs/project_memory.md)，
后续排查先查记忆记录，避免把历史猜测当成已确认原因。
