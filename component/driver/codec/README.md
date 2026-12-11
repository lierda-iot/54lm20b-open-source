# Codec service and Zephyr backend

The service implements the public `liot_codec.h` API. Board code selects a
constant device using `LIOT_ADD_CODEC(...)` and `config.codecDev`.

Enable `CONFIG_OPENSDK_CODEC`, `CONFIG_I2C`, `CONFIG_I2S` and
`CONFIG_REGULATOR`, then select the required ES8311, ES8374 or ES8375 driver. The
backend requires Nordic TDM, queue depths >= 4, PCLK for both MCLK/BCLK,
16-bit samples, two 16-bit I2S slots, rates <= 48 kHz, and a DT MCLK that is
an integer multiple of the sample rate (at least 128fs). The chip validates
its own more restrictive clock table. ACLK is rejected because I2S does
not expose completion of its asynchronous clock request.

DT must provide enabled `audio-codec`, `codec-power`, `i2s-node0` aliases.
The codec node must be a child of `i2c21`, with its actual 7-bit address.
The codec node is a hardware description: it is not passed to DEVICE_DT_GET.
The fixed regulator owns the power GPIO and startup/off-on delays. A shared
I2C controller is never disabled by this component.

The playback demo now describes ES8311 at address 0x18, confirmed by the
user. Other devices require a matching board overlay and device selection.
ES8374's reference PLL sequence still requires datasheet and board validation.

The BADGE audio_recorder board is separately confirmed by the user to fit
**ES8375**. It selects `CONFIG_OPENSDK_CODEC_ES8375` and `liot_codecDev_ES8375`,
with a dedicated 8 kHz / 4.096 MHz MCLK / analog-microphone profile.
This does not change the existing ES8311 Codec demonstration.
ES8375 checks ID 0x8375 before register writes and uses its own mute, clock,
startup/shutdown and gain definitions. ADC OSR digital gain is -31..32 dB
in 1 dB steps; it does not use ES8311's 6 dB microphone-gain steps.
Its manufacturer-authored Linux baseline is GPL-2.0-only; see
[ES8375_SOURCE.md](ES8375_SOURCE.md) for the pinned source, license and tests.

Initialization obtains power and configures the audio controller, primes its
clocks using private silent blocks, invokes chip init, and stops the stream.
No application PCM is transferred. Start primes clocks again, starts the
chip muted, restores mic gain/output volume, and finally restores mute.
Stop rejects outstanding calls, suspends the chip, issues DROP and waits up
to 100 ms for both DMA slabs to be fully reclaimed. Close similarly supplies
clocks for chip deinit and releases only its own regulator reference.

A dedicated priority-3 thread services DMA every millisecond. It fills idle
TX with silence and drains RX into a bounded software queue. Application
buffers are copied; DMA never points to them. TX uses private 1024-byte
blocks (short tails are padded with zeros). RX tails are retained across
reads, and all progress counts are whole four-byte stereo frames. TX/RX
each have eight software blocks, plus eight DMA slab blocks per direction.
The component uses roughly 45 KB of RAM including its 4 KB thread stack.
Application threads should not starve the pump; hardware still requires
timely interrupt handling.

Read continuously when recording: unread RX eventually fills the eight-block
queue (about 128 ms at 16 kHz). Overflow is reported as `-EOVERFLOW`; data is
not silently overwritten. Stream errors remain latched until stop/start.
Finite timeouts are shared across the entire request and partial progress
is returned on timeout. A no-wait call drains available queue capacity and
returns `-EAGAIN` if incomplete. Lifecycle/register APIs are thread-only;
stop/close return `-EBUSY` while I/O is outstanding. Retain the handle on a
failed close and retry cleanup. Never reuse a handle after successful close.

Hardware rollback is best-effort when the bus, supply or DMA shutdown itself
fails; do not bypass a reported shutdown failure to cut supply or reuse DMA.

## Verification (2026-11-04)

Host tests cover lifecycle/error rollback, saved settings, partial transfers,
busy close, private clock priming, DMA reclamation, regulator reference
balance, failed-read output preservation, and total timeout budgets. The
mock transport does not prove IRQ ordering or actual signal timing.

These host regressions were run during development. Their test harness is
not present in the current checkout and is not included in this commit;
the results above are historical verification, not commands runnable from
this checkout.

The nRF54LM20B compile/link check passed with the actual component CMake/Kconfig,
both device drivers, service and backend. It uses NCS v3.4.1 / Zephyr 4.4.2,
toolchain 4f5b6ad6dd. This differs from the repository's documented v3.4.0
baseline. No hardware flash, microphone/speaker test, PLL validation or
clock waveform validation was performed. No SDK installation was modified.

## Cross-machine verification / 跨机器验证

This commit is prepared for cross-machine verification. The recorded checks
were completed on the current Windows machine with NCS v3.4.1, Zephyr 4.4.2
and toolchain 4f5b6ad6dd. Build/flash paths are selected through existing
environment overrides; no machine-specific SDK install paths are committed.
The repository default remains v3.4.0. Compilation with that baseline,
reproduction on another machine, and actual speaker/microphone/clock tests
remain pending. Cross-machine verification has not been claimed as passed.

## Reference sources

Both chip drivers adapt the supplied local esp_codec_dev reference sources
by Espressif Systems (Apache-2.0). No upstream release version was supplied.
Input SHA-256 values:

- device/es8311/es8311.c: 0da6374b8b3bb1dea81b2d2077c2f95683bfb39077086e162f5a1bc98749ca67
- device/es8374/es8374.c: 6ec5e655ebc244cf2cbf0920f7a4f229e9537e73a64a406fcb7c918dfe32c02d
