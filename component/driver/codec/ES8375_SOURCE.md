# ES8375 adapter baseline

`src/liot_codecDev_ES8375.c` adapts the ES8375 register initialization,
shutdown, identity checks, gain/volume scales and clock profile from the
upstream Linux driver by Michael Zhang (`zhangyi@everest-semi.com`),
Copyright Everest Semiconductor Co., Ltd.

This new adapter is **GPL-2.0-only**, matching its upstream source. The license
text is included in [LICENSES/GPL-2.0-only.txt](LICENSES/GPL-2.0-only.txt).
Existing ES8311/ES8374 files retain their existing licenses.

Pinned Linux revision: `4dd10fbbeb9c33709edc89916e19c03c780a0751`.
The downloaded files were compared byte-for-byte against this revision.

| Source | SHA-256 |
| --- | --- |
| [es8375.c](https://github.com/torvalds/linux/blob/4dd10fbbeb9c33709edc89916e19c03c780a0751/sound/soc/codecs/es8375.c) | `0d8426dbe8dbe013498c56f06f949a4381340727feaf9ed1ed73fb1566fc21f7` |
| [es8375.h](https://github.com/torvalds/linux/blob/4dd10fbbeb9c33709edc89916e19c03c780a0751/sound/soc/codecs/es8375.h) | `858542c050906bdb33bbdbce76edc478caafda425c156708d305e213924604f2` |

## Supported profile

- ES8375 at the board's 7-bit I2C address 0x18. Read 0xFD/0xFE and require
  0x83/0x75 before writing initialization registers.
- 8 kHz sample rate, 4.096 MHz MCLK, two LE16 I2S slots; MCU supplies clocks.
- Upstream 512fs coefficient row: registers 0x04..0x0B are
  `1D 03 35 11 1F 00 95 07`, ADC OSR gain 0x19 starts at `1F`.
  The upstream row is marked `dvdd_vol=2` and accepts either interface-voltage
  group; BADGE has 1.8 V I/O and its separately enabled 3.1 V analog rail.
- Analog microphone selection, not DMIC. Unsupported clock/format profiles
  return `-ENOTSUP` before chip writes; no extrapolated divider values.
- ADC OSR **digital** gain: -31..+32 dB in integer 1 dB steps. Register 0x19
  contains `gain_db + 31`; this does not claim to control analog PGA gain.
- DAC logical volume 0..100 maps to -95.5..0 dB in 0.5 dB steps at 0x21.
  Playback mute (0x15 bit 6) is independent of ADC output mute (0x16 bit 5).
- Start leaves the DAC muted so the service can restore volume before unmute.
  Record start enables ADC output; playback start keeps ADC output muted.
- Init ends in muted standby; deinit uses upstream shutdown order. Because
  the service calls deinit after a failed init, deinit repeats the ID check
  and avoids writing shutdown registers to a different chip.

This is a dedicated OpenSDK device object selected by `LIOT_ADD_CODEC(...)`
and `config.codecDev`, using the existing Codec service/Zephyr port.
No Linux ALSA, regmap, DAPM, regulator or clock framework is copied.
The board/port continue to own GPIO power, I2C addressing and MCU clocks.
Each register transaction is checked. Stop/deinit make bounded best-effort
safe-state writes and return the first error instead of concealing it.

## Verification

```bash
bash component/driver/codec/tests/run_es8375.sh
./examples/L-BT05M2A0-N-BADGE/demo/audio_recorder/build.sh
```

The register mock checks unsupported formats/clocks, both ID bytes and
probe errors (including init-failure cleanup), exact clock values, AMIC,
record/playback/duplex mute separation, startup settling, shutdown, gain
boundaries/fractions/NaN/Inf, volume endpoints and injected read/write errors.
The BADGE recorder builds with ES8375 selected. These checks do not verify
actual microphone/speaker behavior, analog power sequencing or waveforms.
