# MP3 上传与 Flash 解码播放

首版直接集成在 codec 例程，采用参考 CAT.1 工程的 libmad 0.15.1b C 源码，
未链接原 `libliot_audio2.a`。支持 Layer III、16 kHz、单声道，建议先使用 64 kbit/s CBR。
不支持 44.1/48 kHz、立体声输出、运行时重采样或 AAC。

## 上板步骤

1. 按 [README](../README.md) 确认 External memory、耳机和电源连接。
2. 在 `prj.conf` 注释播放模式，启用 `CONFIG_CODEC_DEMO_PCM_UPLOAD=y`，编译烧录。
   即使已有 PCM 上传固件，也需要先更新为支持 MP3 的上传固件。
3. 电脑转换并上传 10 秒 MP3；关闭串口监视器后执行上传工具：

```bash
ffmpeg -i "/home/rogen/zephyrproject/Music/Always Online.mp3" \
  -ar 16000 -ac 1 -c:a libmp3lame -b:a 64k \
  "/home/rogen/zephyrproject/Music/test.mp3"

# 在 codec 目录执行，串口号按实际设备修改
/usr/bin/python3 tools/upload_pcm.py   --port /dev/ttyACM2 --baud 921600 --format mp3   --file "/home/rogen/zephyrproject/Music/test.mp3"
```

4. 确认 `UPLOAD PASS`，恢复 `CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y`，关闭上传选项，
   重新编译烧录。原 Flash 文件保留，上电会按元数据自动选择 MP3 解码。
5. 确认片段可辨识、双耳有声、播放连续且结尾正常，再去掉 `-t 10` 转换整曲并重复上传。
   上传覆盖原歌曲，不支持断点续传。音量仍使用 `CONFIG_CODEC_DEMO_VOLUME=80`。

当前固件 UART20 为 921600 8N1；上传工具默认仍为 115200，需显式指定 `--baud 921600`。切换上传/播放仍需重新编译烧录，没有运行时菜单。
PCM 继续使用原命令或明确指定 `--format pcm`；不能把 MP3 当原始 PCM 发送。

## 预期日志

以下为字段示意，不是实机成功记录，数字以实际文件和运行结果为准：

```text
[FLASH] Song: MP3, ... bytes, CRC32=0x........
[FLASH] Song CRC verification: PASS
[MP3] Audio byte range: ... (tags excluded)
[MP3] First frame: 16000 Hz mono, 576 samples, bitrate=64000
[PLAY] MP3 playback starts, volume 80%
[PLAY] MP3 decoded/queued ... samples (... ms)
[PLAY] MP3 all ... samples queued (... ms); waiting for audio tail
[MP3] Frames=... recoverable_errors=...; decode avg/max=.../... us
[MP3] Flash read total/max=.../... us; heap requested current/peak=.../... bytes
[MP3] Playback thread stack unused=... bytes
[PLAY] MP3 playback finished; reset to play again
```

读取、解码、I2S 或停止失败时打印 aborted，不打印成功结束。
不支持的采样率/声道会在电脑端或板端拒绝。`recoverable_errors` 非零时检查文件和听感；
连续恢复错误超过 16 次、输入无法前进或截断末帧时终止。
libmad 未裁剪编码器延时及 gapless 填充，实际解码时长可能略长于 FFmpeg 输入时长。

## 存储、缓存与调度

- 沿用原分区：头部 4 KiB 元数据，中间 8380416 字节歌曲，末尾 4 KiB 自检。
  MP3 保持压缩字节写入，奇数文件长度合法，EOF 保护字节只补在 RAM。
- PCM 沿用 PCM1/32 字节头；MP3 使用 AUD2/version 2/64 字节头，字段见移植计划。
  上传完成整体读回 CRC 后才写提交标记；旧固件不会把 AUD2 当 PCM 播放。
- 解码输入区 4096+8 字节，保留 `next_frame` 未消费数据；整个播放周期保留
  main_data/bit reservoir、overlap 和合成状态，不能每读一块重新初始化。
- 跳过有界 ID3v2 开头标签，剥离 ID3v1/APE 尾标签。损坏标签或帧会被拒绝或有限恢复。
- 静态解码上下文包含 frame、synth、输入和一帧 LE16 输出；专用 heap 16 KiB 用于
  libmad 内部动态分配。日志中的 heap 峰值为请求字节数，不含分配器和分配头开销。
  解码线程栈 16 KiB，打印剩余栈空间，实测后再判断是否需要调整。
- 预解码两帧，逐帧输出到 1024 字节双时隙发送缓存；不足块样本跨帧拼接。
  解码期间底层队列/DMA 继续发送。解码线程优先级 4，音频 pump 优先级 3，
  保证 pump 可抢占解码；结束时恢复原线程优先级。
- 最终补齐最后一个块，追加 512 ms 静音并等待 512 ms，再停止。队列深度改变时
  需重新评估尾部等待。当前后端缺数据会补零，没有逐次欠载计数，耗时日志和
  write 成功都不能替代实际听音。

16 kHz MPEG-2 的一帧通常为 576 样本，即 36 ms。日志计时不包含 I2S 排队等待，
需要结合 Flash 读取最大耗时和实际听感判断余量；连续播放性能尚待实机确认。

## 协议增量

保留 LPCM version 1 帧、命令 1～5、序号去重和 CRC。新增：

| 命令 | 请求 | 应答 |
| --- | --- | --- |
| CAPS=6 | 空 | arg=格式掩码（bit0 PCM、bit1 MP3），extra=最大元数据版本 2 |
| BEGIN_AUDIO=7 | 20 字节：length:u32、crc:u32、format:u32、rate:u32、channels:u16、bits:u16 | 与旧 BEGIN 相同，开始覆盖上传 |

首版 format=1（MP3）、rate=16000、channels=1、bits=16（解码输出位宽）。
DATA/END/ABORT 不变，CRC 对原始压缩文件计算，不对解码 PCM 计算。
电脑工具在擦除前查询 CAPS、检查两个相邻 MP3 帧头；完整文件由板端逐帧检查。
`--info` 只显示容量和已提交文件字节数，不把压缩文件字节数换算成 PCM 时长。

## 验证状态

本轮只做 codec 集成构建和工具语法检查，不新增独立测试工程、主机模拟或单独解码测试。
NCS v3.4.0 / Zephyr 4.4.0、nRF54LM20B 构建通过：

| codec 模式 | 内部 Flash 占用 | 应用 RAM 占用 | 构建目录 |
| --- | --- | --- | --- |
| PCM/MP3 播放 | 156848 B | 129464 B / 496 KiB | `gccout/demo_codec/v3.4.0/build` |
| PCM/MP3 上传 | 83856 B | 72120 B / 496 KiB | `gccout/demo_codec_mp3_upload/v3.4.0/build` |

上表 RAM 为链接分配，包括静态上下文、专用 heap、缓存和栈，不是实测动态使用峰值。
默认构建目录仍为播放模式；另一个目录为同一 codec 例程的上传配置，不是独立测试程序。
若直接使用已构建的上传镜像，在 codec 目录执行：

```bash
BUILD_DIR=/home/rogen/zephyrproject/open_sdk/gccout/demo_codec_mp3_upload/v3.4.0/build ./download.sh
```

上传完成后恢复默认 `./download.sh` 烧录播放镜像。后续修改源码时需要按对应模式重新构建，
不要把旧构建目录中的固件当成最新版本。

上传、解码、播放、断电保持、原 PCM/录音/自检的功能回归统一在 codec 例程上板完成。
尚未烧录或获取实机听音结果，VBR、音质和实时性能暂不作为已验证能力。
