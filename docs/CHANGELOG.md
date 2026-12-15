# Changelog

All notable user-facing changes to Lierda SDK for nRF54LM20B are documented here, grouped by SDK version rather than individual Git commits.

SDK versions are independent of the nRF Connect SDK (NCS) version. For example, NCS `v3.4.0` identifies the platform dependency, not a Lierda SDK release.

---

## Versioning Convention

The changelog follows the extended version notation used by the Lierda SDK documentation:

- **MAJOR**: Significant architecture changes or incompatible API changes, for example `v1.0` to `v2.0`.
- **MINOR**: Backward-compatible additions such as supported models, drivers, APIs, or demos, for example `v1.0` to `v1.1`.
- **PATCH**: Bug fixes and performance improvements, for example `v1.1.patch01` and `v1.1.patch02`.
- **Pre-release**: Append `-beta` to a version, for example `v1.0-beta`.
- **Unreleased**: Changes not yet assigned an SDK release version and release date. Move them into a dated version entry when the release is finalized.

These version numbers are format examples, not previously published releases. No SDK version or release tag has been assigned to the current baseline.

---

## Change Types

Use the following categories when applicable; omit categories with no changes.

| Type | Description |
| --- | --- |
| **Added** | New model support, drivers, public APIs, components, or demos |
| **Changed** | Changes to existing behavior, configuration, performance, or integration |
| **Deprecated** | Features scheduled for removal but still available |
| **Removed** | Removed APIs, drivers, components, or demos |
| **Fixed** | Functional defects and stability fixes |
| **Security** | Security fixes and security-related dependency changes |

Known limitations are recorded separately from completed changes. A peripheral capability or source-code addition does not imply completed board validation.

---

<!-- CHANGELOG_PLACEHOLDER -->

## [Unreleased]

Initial SDK source baseline integrated into `main` on **2026-12-08**, based on commit `293558f`. This date records source integration, not a published SDK release. The build limitations below must be resolved before treating this baseline as a directly buildable release.

### Added

- **BADGE electronic badge menu**: Add the [e_badge example](../examples/L-BT05M2A0-N-BADGE/demo/e_badge/README.md) with eight user-provided v3 icons, circular swipe navigation, arrow buttons and return navigation. Settings provide immediate day/night theme switching and a font-size placeholder. The recorder includes v3 day/night recording and history pages, hold-to-record/release-to-save (15 seconds), streamed Flash saving, playback/pause/resume, scrollable history and confirmed deletion. Reuse the standalone recorder backend and share its PCM workspace with the menu draw buffer; the remaining five feature pages contain only a return button. Preserve selection on return and cancel actions after touch faults. Theme preferences currently last until reboot. Losslessly compress both icon sets with row RLE; the menu-only RLE stage reduced Flash from 1348992 to 521584 bytes while keeping UI behavior and pixel values; audio integration adds its own code and resources.

- **BADGE music player**: Add the [circular music player](../examples/L-BT05M2A0-N-BADGE/demo/music_player/README.md) with USB MP3 import, confirmed first-use erasure of its independent 4 MiB Flash area, streamed libmad decoding, and ES8375 8 kHz mono playback. Keep the cover empty; wire play/stop, single-track restart, elapsed time, and frame-derived duration. Include local transcoding/import tools. MP3 import and playback have been confirmed on hardware with the battery connected; ID3 display and seeking remain pending.

- **BADGE audio recorder**: Add the standalone [15-second recorder](../examples/L-BT05M2A0-N-BADGE/demo/audio_recorder/README.md), with RAM capture, Flash history, playback, scrolling, and confirmed deletion. Include the ES8375 driver with source/license notes and microphone LDO2 power configuration.

- **Target platform**: Add the nRF54LM20B SDK framework based on NCS `v3.4.0` and Zephyr, with an external NCS workspace and matching Nordic toolchain.
- **Common APIs and platform ports**: Add display, audio Codec, logging, and software clock services, a shared `user_main()` application entry point, and Zephyr platform ports for LCD, Codec, and CDC ACM.
- **Display driver**: Add the GC9B72 360 × 360 RGB565 driver, display initialization, pixel transfers, and backlight control through the common LCD API and sQSPI platform port.
- **Touch driver**: Add BL6178 single-touch input with reset, interrupt handling, frame validation, input state reporting, and optional polling diagnostics.
- **Audio drivers**: Add ES8311 and ES8374 device implementations and the common Codec service for audio streaming and control. Device-specific and platform restrictions are documented in the [Codec component guide](../component/driver/codec/README.md).
- **USB communication and logging**: Add CDC ACM byte-stream communication, bounded transmission queues, connection status and statistics, log levels and formatting, and a backend for deferred Zephyr logging.
- **Third-party libraries**: Integrate LVGL `8.3.10` and libmad `0.15.1b` for graphics and MP3 decoding. Integration does not imply that a standalone demo is provided for every library.
- **BADGE example sources**: Add the `L-BT05M2A0-N-BADGE` LCD example source and configuration for nine-point touch verification, a clock/settings interface, brightness control, image menus, display animation, and refresh benchmarks. The default UI and entry scripts still have unresolved dependencies; see Known Issues.
- **Board power sequencing**: Add LCD/TP power preparation using the NCS nPM1300 regulator driver and BUCK2 configuration in the BADGE example.
- **Documentation**: Add English and Chinese SDK guides, nRF54LM20B memory/peripheral resource tables, NCS installation-layout documentation, and board-specific example instructions.

- **Optional display/touch devices**: Integrate the [CO5300 466 × 466 display profile](../component/driver/lcd/README.md) and [CST820 input driver](../component/driver/tp/cst820/README.md) as common components; preserve GC9B72 as the default display driver.

### Changed

- Keep libmad vendor sources and build/configuration files unchanged; e_badge wraps the existing allocator ABI in its own application layer to bind the shared audio workspace.

- Integrate Flash-streamed MP3 playback into e_badge with the v3 day/night music page, pause/resume, single-track restart/repeat and USB import. Split the 4 MiB NOR into 2 MiB recording (8 clips) and 2 MiB music, reject imports over committed legacy recordings by default; permit music-partition-only cleanup with separate explicit legacy-erasure consent, and serialize recorder/music use of Codec and the shared draw/PCM/decoder/heap workspace. Standalone demo layouts remain unchanged; songs from the former whole-chip layout require reimport. Board playback verification is pending.

- Set the e_badge pixel sQSPI clock to 64 MHz while retaining 8 MHz register commands. Increase its LVGL draw buffer and GC9B72 transfer chunk, tighten carousel invalidation bounds, and cache image decoder state to reduce refresh gaps. Other applications retain the 40-line GC9B72 default. The badge LCD TE pin is unconnected; physical tearing and 64 MHz operation still require board validation.

- Make the audio recorder independent of the removed DK example: keep its LVGL display port locally and reuse `tools/build/environment.sh` plus the shared NCS cache helper.

- Reorganize the standalone test project into common components under `component/`, board applications under `examples/`, project rules under `rules/`, and helper tools under `tools/`.
- Separate public functionality, device-specific protocols, and Zephyr platform operations. CDC ACM provides the common transport for logging without a separate LOG driver or LOG port.
- Add sQSPI high-speed configuration and separate register-command timing from pixel-transfer timing. The LCD component uses a 32 MHz default and offers a 64 MHz configuration requiring board/panel validation.
- Place board-specific peripherals, pins, power configuration, operating procedures, and validation notes in the corresponding example documentation. Keep the root SDK guides focused on nRF54LM20B and common SDK integration.
- Standardize Doxygen comments in the CDC ACM, Codec device, LCD device, and BL6178 public headers without changing their declarations.

- Dispatch brightness through an optional panel callback under the common LCD API lock/runtime-PM scope, with PWM fallback for existing drivers. Make CST820 coordinate mapping independent of removed DK application symbols.

### Removed

- Replace the original root-level SPI Flash sample layout with the SDK component and example structure.
- Exclude historical nRF54LM20B DK examples, the nRF54L15 DK Aliro example, Aliro integration, and redundant hardware/chip documents from the current source package.
- Remove the CDC ACM and LCD component host-test harnesses and unused directory placeholders. The BADGE nine-point state-machine test remains in its example directory.

### Fixed

- Keep MP3 INFO queries independent of the Flash/audio worker, return explicit initialization/storage status, report USB protocol startup and control requests, and add port enumeration plus host timeout diagnostics to the importer.

- Correct GC9B72 command/address framing, RAMWR transaction continuity, and RGB565 byte ordering to address incorrect display output.
- Improve BL6178 release-event handling and invalid-frame/read-error recovery to prevent stale pressed states; preserve the final press sample before delivering a short-touch release.
- Disable native CDC ACM transport logging on the same log path to prevent recursive USB log feedback.
- Clear malformed NCS-derived cryptographic configuration cache entries during reconfiguration to avoid incremental-build Kconfig string-quoting errors, while preserving valid user overrides.

### Known Issues

- **LCD example build dependencies**: BADGE LCD `build.sh` and `download.sh` still invoke scripts under the removed `examples/nrf54LM20B/demo/dzbj/` directory. The default UI also references LVGL adaptation code, pages, and images from that directory. These dependencies must be migrated before the example can be rebuilt through its documented entry points.
- **Root shortcuts**: The root Makefile still references removed examples and test scripts. Updating the documentation does not restore these commands.
- **Validation status**: Historical compilation and board results do not validate the current reorganized source tree. A fresh build and relevant hardware checks remain required after dependency migration; 64 MHz display operation is not guaranteed for every board or panel.
- **Touch compatibility**: Spatial offset and panel-firmware compatibility have not been established as resolved. Nine-point testing verifies reported positions; it does not calibrate coordinates or update touch firmware.
- **Audio validation**: ES8374 PLL settings and hardware behavior still require validation. The recorded Codec compile check used NCS `v3.4.1`, not the documented `v3.4.0` baseline; baseline reproduction remains pending. The ES8375 recorder is built against NCS `v3.4.0`; this does not validate ES8374 or replace board-level audio checks.
- **Power management scope**: nPM1300 integration covers display power preparation and the recorder microphone LDO2 supply. There is no standalone PMIC demo or complete validation of charging, supply switching, and button-controlled power management.
- **Reserved functionality**: `precfg`, `ota`, and `secboot` remain placeholders without common SDK implementations. Their presence does not indicate a working configuration generator, OTA solution, or secure boot integration.

See the [SDK guide](../README.md), [Chinese SDK guide](../README_ZH.md), [NCS dependency guide](../component/basePkg/ncs/README.md), and [BADGE LCD example guide](../examples/L-BT05M2A0-N-BADGE/demo/lcd/doc/demo_lcd.md) for configuration details and verification scope.
