# PCM 转换与串口写入 Flash

本文保留 PCM 用法。现已扩展 MP3 上传，同一上传模式使用 `--format mp3`，
转换参数、协议增量和播放步骤见 [MP3 上传播放](mp3_playback.md)。

上传模式接收电脑端发送的原始 PCM，并保存到板载 8 MiB sQSPI Flash。
上传模式不会自动播放；上传后切换 [Flash 播放模式](flash_playback.md) 读取并播放。
当前工程默认选择 Flash 播放模式，执行本文上传步骤前先切换到上传模式并重新编译烧录。
用户已确认实机成功上传 10 秒歌曲：320000 字节、CRC32 `0xfccc9434`、耗时 71.9 秒。

## 1. 用 FFmpeg 转换 MP4

安装 [FFmpeg](https://ffmpeg.org/download.html)，确认终端能执行 `ffmpeg -version`。
Windows 将 FFmpeg 的 `bin` 目录加入 PATH，或使用可执行文件完整路径；
Linux 可使用发行版软件包管理器安装。转为 **16000 Hz、signed LE16、单声道、无头 PCM**：

```bash
ffmpeg -i "歌曲.mp4" -map 0:a:0 -vn -ar 16000 -ac 1 -c:a pcm_s16le -f s16le "music.pcm"
```

第一次建议仅取 10 秒：

```bash
ffmpeg -i "歌曲.mp4" -map 0:a:0 -vn -t 10 -ar 16000 -ac 1 -c:a pcm_s16le -f s16le "test10s.pcm"
```

10 秒约 320000 字节。源文件必须有音轨；`-map 0:a:0` 选择第一条音轨。
`.pcm` 无文件头，采样格式不能从文件本身自动识别，必须使用上述参数。
工具会拒绝空文件、奇数字节，以及能识别的 WAV/MP4/ID3 头，但不能识别所有错误格式。
FFmpeg 的 `-c:a copy` 不能代替 PCM 转换，它通常保留原来的压缩音频。

参考：[FFmpeg 参数](https://www.ffmpeg.org/ffmpeg.html)、
[PCM 格式](https://ffmpeg.org/ffmpeg-formats.html)。

## 2. 配置开发板与固件

- Board Configurator：开启 **External memory** 并点击 **Write config**，接通板载 Flash。
- Flash 供电按实际焊桥；本板 SB23 断开、SB24 短接，由 VDD:nRF 供电。
- 使用此前查看日志的 UART20：TX=P1.16，RX=P1.17，**921600、8N1、无流控**。
  可沿用板载调试器的 VCOM 或现有串口连接；不需要增加第二路串口。
- 上传模式不启用 LCD；同一组 P2 引脚不同时用于外接 LCD。
- 将 `prj.conf` 的 `CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y` 替换为
  `CONFIG_CODEC_DEMO_PCM_UPLOAD=y`，重新构建烧录：

```bash
cd examples/nrf54LM20B/demo/codec
./build.sh
./download.sh
```

启动日志包含 `PCM/MP3 upload: UART20 ...`。程序随后关闭 UART 日志后端，
让串口专门传输协议帧，等待 Python 工具连接。此时控制台安静是正常现象。
关闭串口助手/串口监视器，确保只有 Python 工具打开该端口。

四个模式在 Kconfig 中互斥，切换时替换 `prj.conf` 中的模式选项后重新编译：

| 选项 | 行为 |
| --- | --- |
| `CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y` | 默认，上电校验并播放已提交歌曲一次，只读取 Flash |
| `CONFIG_CODEC_DEMO_PCM_UPLOAD=y` | 等待串口上传，不自动擦除任何区域 |
| `CONFIG_CODEC_DEMO_FLASH_TEST_ONLY=y` | 仅自检末尾 4 KiB 测试区 |
| `CONFIG_CODEC_DEMO_RECORD_PLAYBACK=y` | 原有麦克风录音/RAM 回放 |

## 3. 电脑端上传

Python 3.8 或更新版本，安装串口依赖：

```bash
python -m pip install pyserial
```

在 codec 目录中执行，端口名按实际串口替换：

```powershell
# Windows
python tools/upload_pcm.py --port COM5 --baud 921600 --file "test10s.pcm"
```

```bash
# Linux
python3 tools/upload_pcm.py --port /dev/ttyACM0 --baud 921600 --file "test10s.pcm"
```

使用 USB 转串口时 Linux 端口也可能是 `/dev/ttyUSB0`。如果没有权限，
按发行版要求给当前用户授予该串口访问权限，然后重新登录。

工具显示容量、时长、CRC、进度，最后输出：

```text
UPLOAD PASS: full Flash readback CRC32=0x........, ... s
Song metadata committed; data persists across reset. Music playback is a separate step.
```

只有最终长度和 Flash 整体读回 CRC 都一致才报告成功。上传会替换原歌曲，
新传输 BEGIN 成功后旧歌曲立即失效；传输失败/中断时从头重传，不支持断点续传。
每包确认丢失会自动重发最多 3 次，固件会返回缓存应答，避免重复擦写同一包。
单次应答超时默认 10 秒，慢设备/大文件可加 `--timeout 60`。
此前使用 115200 波特率时，理论有效数据上限约 11.52 KB/s，320000 字节至少约 28 秒，
实际还包括协议、擦写和校验时间。电脑端按已到达字节读取应答，避免为每包不足
256 字节的应答额外等待串口读取超时。此前 71.9 秒实测来自旧版应答读取实现，
当前优化后的实际耗时需重新验证。上传工具默认值仍为 115200，当前固件为 921600，需显式指定 `--baud 921600`。

查看容量和已提交文件长度（不写 Flash）：

```bash
python tools/upload_pcm.py --port COM5 --baud 921600 --info
```

断电重启上传固件后，执行 `--info` 应仍显示相同的已提交长度。此命令只检查元数据
签名/CRC 和范围，不重新扫描全部歌曲数据；上传结束时已经做过整体读回 CRC。
`--baud` 必须与固件 UART20 设备树波特率一致，仅修改电脑端参数不会改变固件波特率。

## Flash 与 RAM 布局

| 地址范围 | 大小 | 用途 |
| --- | --- | --- |
| `0x000000～0x000FFF` | 4096 字节 | 歌曲元数据 |
| `0x001000～0x7FEFFF` | 8380416 字节 | 原始单声道 PCM |
| `0x7FF000～0x7FFFFF` | 4096 字节 | 原 Flash 自检区，上传不修改 |

数据区可容纳约 261.89 秒的当前格式 PCM。无文件系统，仅保存一首歌。
BEGIN 擦除元数据；DATA 到达新 4 KiB 扇区时按需擦除，并逐包写入、读回比较。
只擦除新文件实际占用的扇区，旧文件尾部可能保留，播放端必须以新元数据长度为准。

元数据共 32 字节，所有字段为小端 u32：

| 偏移 | 内容 |
| --- | --- |
| 0 | `PCM1` 标识 |
| 4 | 格式版本 1 |
| 8 | 采样率 16000 |
| 12 | 声道/位宽：`0x00010010` |
| 16 | PCM 字节数 |
| 20 | 完整 PCM 的 CRC32/IEEE |
| 24 | 前 24 字节的 CRC32/IEEE |
| 28 | `GOOD` 提交标记 |

END 验证接收 CRC，再扫描整个 Flash 数据区检查 CRC；写入前 28 字节元数据后，
单独写入提交标记并读回核对。掉电或传输中断时，不会将未完成的上传当成有效歌曲。
这不保留上一首歌曲的原子回滚能力；若需双版本恢复，后续需要两份存储区。

RAM 中只有 4096 字节 UART 接收环形缓存、最大 1024 字节协议载荷、1024 字节
Flash 校验缓存及少量控制数据，不将整首歌曲装入 RAM。上传模式的固件实际总 RAM
占用见构建结果，还包括系统栈和已链接组件。

## 协议与代码

`src/pcm_upload.c` 处理 UART 接收中断、帧 CRC、序号和重复包应答；
`src/pcm_store.c` 处理分区边界、扇区擦除、写后读回、完整校验和提交；
`tools/upload_pcm.py` 是配套电脑端工具。

协议帧：`LPCM`（4 字节）+ version（u8=1）+ command（u8）+ payload length（u16）+
seq（u32）+ payload + CRC32（u32）。多字节小端，CRC 覆盖 version 到 payload 末尾，
不包括 magic。payload 最大 1024 字节；默认每包 512 字节 PCM。

| command | 请求载荷 |
| --- | --- |
| 1 HELLO | 空；查询容量与已提交长度 |
| 2 BEGIN | length:u32、CRC:u32、rate:u32、channels:u16、bits:u16 |
| 3 DATA | 文件内 offset:u32 + PCM 字节 |
| 4 END | 空；全文件校验并提交 |
| 5 ABORT | 空；取消当前会话 |

应答 command 为原命令 OR `0x80`，payload 固定 12 字节：status:i32、arg:u32、extra:u32。
status 为 0 或负 errno。HELLO 的 arg/extra 为容量/已提交长度，其他应答的 arg 为已接收偏移；
END 成功的 extra 为已提交文件 CRC。60 秒无完整有效请求会取消未完成会话；重新上传即可。

## 验证记录（2026-11-06）

- NCS v3.4.0 / Zephyr 4.4.0、nRF54LM20B 上传模式编译链接通过：
  Flash 83472 B，RAM 59824 B，可用应用 SRAM 496 KiB。
- 电脑端工具与实际 C 接收/存储代码在 NOR/UART 模拟环境中联通验证：
  跨扇区上传、Flash 整体 CRC、元数据跨重启保留、丢失 DATA 应答后的重复包处理、
  上传中断后保持无效、损坏帧拒绝及重新同步、Flash 数据损坏后拒绝提交、
  末尾自检区保持不变、空/奇数长度/带 WAV 头文件拒绝，均通过。
- 模拟检查使用 GCC 的严格警告和未定义行为检查；不替代真实 UART 收发和 Flash 擦写。
  用户后续已确认实机输出 `UPLOAD PASS`：320000 字节、CRC32 `0xfccc9434`，耗时 71.9 秒。
  断电重启后需在上传模式下用 `--info` 确认已提交长度保留；播放模式不运行上传协议。
