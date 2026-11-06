# 从外部 Flash 播放 PCM / MP3 歌曲

当前默认 `CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y`。上电检查已提交的歌曲元数据，
完整扫描文件并校验 CRC，然后通过 ES8311 播放一次，结束后停止。复位可重新播放。
PCM 沿用以下路径，MP3 自动分流到 libmad，详见 [MP3 上传播放](mp3_playback.md)。
播放模式只读取外部 Flash，不擦除或写入歌曲、元数据和末尾自检区。

## 使用已有歌曲

用户已通过 UART20 上传 10 秒歌曲，长度 320000 字节、CRC32 `0xfccc9434`。
沿用原接线，确认 Board Configurator 的 External memory 开启、耳机插紧、
P105 的 2—3 短接，然后在 codec 目录执行：

```bash
./build.sh
./download.sh
```

普通 `download.sh` 更新内部固件；当前 HEX 只包含内部固件地址，没有外部歌曲数据，
默认烧录命令不请求擦除外部 Flash。不要额外执行外部 Flash 擦除操作。
切换播放固件后，无需重新上传现有歌曲。串口日志使用 UART20、921600 8N1。

正常日志示例：

```text
[FLASH] Song: PCM, 320000 bytes, CRC32=0xfccc9434
[FLASH] Verifying complete song before playback
[FLASH] Song CRC verification: PASS
[PLAY] Starting in 1 second: ES8311, 16000 Hz LE16 mono -> two I2S slots
[PLAY] Playback starts, volume 80%
[PLAY] Queued PCM .../320000 bytes (.../10000 ms)
[PLAY] All 320000 PCM bytes queued; waiting for audio tail
[PLAY] Playback finished; reset to play again
```

进度行每约 5 秒打印，描述的是进入发送队列的数据量，不等于已经从耳机播放的数据量。
无有效元数据、CRC 不符或 Flash 读取失败时停止，不播放不完整歌曲。
Codec 初始化、传输或停机失败也会打印错误，失败路径不会打印播放成功结束提示。

## 数据格式和缓存

本节描述上传工具保存的 16000 Hz、signed LE16、单声道原始 PCM 路径。
ES8311 为单声道 Codec；每个 2 字节样本复制成两个相同的 I2S 时隙，共 4 字节：

```text
外部 Flash 的 PCM 数据区（0x001000 起）
    ↓ 交替读取
RAM A：4096 字节单声道 PCM，128 ms
RAM B：4096 字节单声道 PCM，128 ms
    ↓ 每次最多取 512 字节单声道数据
TX 缓存：最多 1024 字节双时隙 PCM，16 ms
    ↓ liot_codec_write() 复制数据并排队
Zephyr 发送队列 → DMA → I2S → ES8311 → 耳机
```

先预读 A、B，再启动播放。A 发送完后重新填充 A，处理 B，再交替继续。
填充缓存时，之前进入后台队列的数据由 I2S DMA 继续发送。
单声道数据速率为 32000 字节/秒，I2S 双时隙速率为 64000 字节/秒。
整个歌曲不进入 RAM；两个 PCM 数据缓存合计 8192 字节，另有各块的长度/偏移、
1024 字节 TX 缓存、存储层校验缓存及底层 DMA/队列和线程栈。

最后一块按真实长度发送，包括小于 4 KiB 或 512 字节的文件尾部，不多读歌曲范围。
PCM 位模式保持不变，不做额外的软件增益、归一化、降噪或重采样。
音量由 `CONFIG_CODEC_DEMO_VOLUME=80` 控制。

`liot_codec_stop()` 会丢弃未发送的 PCM。因此歌曲发送完后追加 512 ms 静音，
再等待 512 ms 后停止，避免截掉结尾。此策略依赖当前后端最多约 12 个 16 ms 待发送块，
不是通用 drain 接口，修改队列深度或采样格式时需重新评估。

如果单次 Flash 读取达到 64 ms，打印 refill 耗时警告。过长读延迟可能导致断音；
当前后端在没有数据时会发送零样本，未提供逐次欠载计数。模拟通过不代表已经验证
实机持续播放无断音，需要实际听音并观察日志。

## 更换歌曲

当前播放模式不监听 Python 上传协议，运行上传工具会超时。更换歌曲时：

1. 将 `prj.conf` 中的播放模式替换为 `CONFIG_CODEC_DEMO_PCM_UPLOAD=y`，编译烧录。
2. 关闭串口监视器，通过原工具上传新 PCM，确认 `UPLOAD PASS`。
3. 恢复 `CONFIG_CODEC_DEMO_FLASH_PLAYBACK=y`，编译烧录，重新上电播放。

用户当前 WSL 的系统 Python 已有 pyserial；上传示例：

```bash
/usr/bin/python3 tools/upload_pcm.py --port /dev/ttyACM1 --baud 921600 \
  --file /home/rogen/zephyrproject/Music/test10s.pcm
```

## 代码与验证

- `src/pcm_playback.c`：双缓存读取、单声道转双时隙、播放进度及尾部处理。
- `src/pcm_store.c`：元数据检查、受分区边界约束的读取、整首歌曲 CRC 校验。
- `src/demo_codec.c`：按互斥模式选项进入对应例程。

以下为引入 MP3 前的历史验证记录，不代表 MP3 实机结果。历史版本
2026-11-06 本机 NCS v3.4.0 / Zephyr 4.4.0、nRF54LM20B 构建链接通过，
Flash 91552 B、RAM 66000 B（应用 SRAM 区域 496 KiB）。原上传端到端模拟回归也通过。
主机模拟使用实际 C 播放和存储代码，验证了 11 种文件长度（2～320000 字节，
含缓存边界和短尾部）的每个 TX 样本、双时隙复制及尾部静音；另通过 11 种故障场景，
包括未提交数据、CRC 错误、预读/播放中读取失败、Codec 初始化/启动失败、短写/超时和
停止/关闭失败，并检查了存储读取的范围、对齐和上传期间互斥条件。
检查中若调用任何 Flash 写入/擦除会失败；所有场景通过。
使用严格编译警告及地址/未定义行为检查，关闭当前环境不支持的泄漏检查。
尚未由助手烧录，实际听音和连续播放表现待用户确认。
