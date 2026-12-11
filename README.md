# Lierda SDK for nRF54LM20B

**English | [简体中文](README_ZH.md)**

# 1 Introduction

Lierda SDK (OPENSDK) is a software development kit for the Nordic nRF54LM20B microcontroller. The current project primarily targets **nRF54LM20B** and is based on **nRF Connect SDK (NCS) v3.4.0** and **Zephyr RTOS**. It provides common APIs, device drivers, platform ports, and board examples for peripheral integration and application development.

The SDK includes display, touch, USB CDC ACM communication and logging, audio Codec, software clock, and third-party graphics/audio components. This guide covers microcontroller resources, SDK architecture, common components, and the development environment. Peripheral selection, pin assignments, power supplies, operating procedures, and verification instructions for individual boards belong in their example documentation.

Directories such as `precfg`, `ota`, and `secboot` are placeholders; their presence does not mean the corresponding features are implemented. Supported functionality is defined by the public APIs, build configuration, component documentation, and official release feature list.

# 2 OPENSDK Architecture

For development and integration, OPENSDK is organized into a base platform layer, an SDK system layer, and a user layer.

```text
+---------------------------------------------------------------------+
| User layer                                                          |
| examples/<board>/demo/<example>/                                    |
| Application logic, UI, example configuration, devicetree overlays   |
+---------------------------------------------------------------------+
| SDK system layer                                                    |
|                                                                     |
| Public APIs: kernel/lierda_api/                                     |
|   LCD API    Codec API    LOG API    Time API                       |
|                  |                         |                        |
| Device drivers: driver/             Third-party: thirdparty/        |
|   LCD    Touch    Codec    CDC ACM     LVGL    libmad               |
|                  |                                                  |
| Platform ports: kernel/port/zephyr/                                 |
|   Buses, GPIO, PWM, power, synchronization, threads, and resources  |
+---------------------------------------------------------------------+
| Base platform layer                                                 |
| nRF Connect SDK / Zephyr RTOS / nrfx / Nordic toolchain             |
| Scheduling, memory, clocks, interrupts, native drivers, protocols   |
+---------------------------------------------------------------------+
| Hardware: nRF54LM20B / Lierda modules / product boards              |
+---------------------------------------------------------------------+
```

## 2.1 Base Platform Layer

NCS, Zephyr, and their dependencies provide system startup, task scheduling, memory management, interrupts, clocks, and native peripheral control. NCS uses west to manage multiple source repositories, with CMake, Kconfig, and Ninja forming the build system.

The project uses an externally installed NCS workspace and a matching toolchain. Environment variables can specify their locations. `component/basePkg/ncs/README.md` describes the installed dependency layout; this repository does not include the complete NCS source tree or toolchain.

## 2.2 SDK System Layer

The system layer is modular, with the following responsibilities:

| Module | Responsibility |
| --- | --- |
| `kernel/core` | Shared application entry point connecting Zephyr startup to `user_main()` |
| `kernel/lierda_api` | Public types, parameter validation, lifecycle management, and functional workflows |
| `driver` | Device commands, initialization timing, communication protocols, and device capabilities |
| `kernel/port/zephyr` | Wrappers for Zephyr buses, GPIO, PWM, threads, and synchronization |
| `thirdparty` | Third-party code integrated under each component's original license |

For example, the display call path is:

```text
User application / LVGL
    -> liot_lcd public API
    -> Selected LCD device driver
    -> liot_lcd_port platform port
    -> Zephyr MSPI / GPIO / PWM
```

`liot_log` handles log levels and formatting, then sends output through the common CDC ACM driver and its Zephyr port. CDC ACM also provides general byte-stream communication; there is no separate LOG-specific driver or port. These layers describe the responsibilities of common components. The existing BL6178 driver still uses Zephyr I2C/GPIO interfaces directly and does not have a separate touch platform port.

## 2.3 User Layer

User code is organized under `examples/` by board and example. Applications using the shared entry point follow this startup path:

```text
Zephyr startup
    -> component/kernel/core/main.c: main()
    -> int user_main(void) in the selected example
```

`user_main()` executes in Zephyr's main thread, whose stack size is configured by `CONFIG_MAIN_STACK_SIZE`. Each example provides a single application entry point. Applications with their own `main()` should integrate components through their own build setup.

Pins and hardware connections are configured through devicetree and pinctrl, feature options through Kconfig, and source selection through CMake. Applications should access functionality through public headers and select devices and resources through board configuration.

# 3 Directory Structure

The following tree shows common components and SDK support directories. `<board>` and `<example>` represent the directory organization for boards and examples; see [examples/](examples/) for actual contents. Empty directories are placeholders. `gccout/` and local caches are excluded from source releases.

```text
open_sdk/
├── component/
│   ├── CMakeLists.txt
│   ├── Kconfig
│   ├── basePkg/
│   │   └── ncs/
│   │       └── README.md              # NCS dependencies and installation layout
│   ├── driver/
│   │   ├── CMakeLists.txt
│   │   ├── cdc_acm/                   # USB CDC ACM communication and queues
│   │   ├── codec/                     # ES8311 and ES8374 drivers
│   │   ├── lcd/                       # GC9B72 display driver
│   │   └── tp/
│   │       └── bl6178/                # BL6178 touch driver
│   ├── kernel/
│   │   ├── CMakeLists.txt
│   │   ├── core/                      # Shared startup entry point
│   │   ├── include/                   # Reserved for internal headers
│   │   ├── lierda_api/
│   │   │   ├── liot_codec/            # Audio API
│   │   │   ├── liot_lcd/              # Display API
│   │   │   ├── liot_log/              # Logging API
│   │   │   └── liot_time/             # Software clock
│   │   └── port/
│   │       └── zephyr/                # CDC ACM, Codec, and LCD platform ports
│   ├── thirdparty/
│   │   ├── lvgl/                      # Graphics library
│   │   └── mp3/
│   │       └── libmad-0.15.1b/         # MP3 decoder library
│   ├── precfg/                        # Configuration placeholder; inc/ and src/
│   ├── ota/                           # OTA placeholder
│   └── secboot/                       # Secure boot component placeholder
├── examples/
│   └── <board>/
│       ├── board_doc/                 # Hardware documentation for the board
│       └── demo/
│           └── <example>/             # Application, configuration, and guide
├── config/                            # SDK-wide configuration placeholder
├── docs/
│   ├── COMMIT_CONVENTION.md           # Commit message conventions
│   ├── CHANGELOG.md                   # SDK release changelog
│   └── commit_history.txt             # Exported commit history
├── rules/
│   ├── PROJECT_GUIDE.md               # Project rules; some historical content pending updates
│   ├── GIT_COMMIT_RULES.md             # Existing Git commit rules
│   ├── BUILD_ENVIRONMENT.md            # Environment setup; some historical content pending updates
│   └── ncs_kconfig_cache.cmake         # Common CMake cache compatibility handling
├── tools/
│   ├── build/
│   │   └── environment.sh             # Environment selection, checks, and loading
│   ├── precfg/                        # Generator placeholder; currently empty
│   └── toolchain/                     # Local toolchain installation placeholder
├── gccout/                            # Local build outputs
├── .gitignore
├── Makefile                           # Legacy shortcuts; pending updates
├── README.md                          # English SDK guide
└── README_ZH.md                       # Chinese SDK guide
```

# 4 Supported Device

The current primary target is **nRF54LM20B**.

| Device | CPU | Maximum CPU Frequency | On-chip Flash / NVM | On-chip RAM |
| --- | --- | --- | --- | --- |
| nRF54LM20B | Arm Cortex-M33 with FPU, DSP, and TrustZone | 128 MHz | 2036 KB RRAM (2 MB class) | 512 KB |

The nRF54LM20B uses **RRAM**, rather than conventional Flash, for on-chip non-volatile program storage. NCS exposes it through the flash API and memory partitioning mechanisms. The official capacities are **2036 KB NVM and 512 KB RAM**; see [Nordic's memory and package specifications](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/overview.html-features_and_peripherals). The table covers on-chip resources only. KB denotes 1024 bytes, and external memory is excluded.

These capacities are total chip resources, not memory exclusively available to the application. Bootloaders, partitions, protocol stacks, thread stacks, heaps, display buffers, and coprocessor reservations affect available capacity. In the current NCS secure address mapping, the initial application SRAM node is 511 KB. Refer to the generated `zephyr.dts`, partition configuration, and linker results for the final allocation.

The memory layout is determined by the SoC definitions, partitions, and application configuration. Board devicetrees describe hardware connections and cannot change physical memory capacity. Other microcontroller models require separate porting and verification.

# 5 Peripheral Resources

The following tables describe **nRF54LM20B chip resources**, including communication, audio, analog, timing, wireless, and acceleration units. Instance counts have been checked against the [official peripheral instantiation table](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/chapters/memory.html-topic) and device definitions in the current NCS installation. Hardware capability does not imply that this SDK provides a public API or completed hardware verification for every peripheral.

Rates below refer to bus clocks, physical-layer bit rates, or sample rates. Timer entries list clock frequencies or resolution; analog and acceleration units do not have a single communication rate. Actual performance also depends on pins, drive strength, load, electrical timing, external devices, and software configuration.

## 5.1 GPIO and Serial Communication

| Peripheral | Quantity | Instances / Channels | Rates and Capabilities |
| --- | --- | --- | --- |
| GPIO | 4 ports, up to 66 pins | P0 / P1 / P2 / P3; exposed pin count depends on package | P2 supports I/O speeds up to 64 MHz; P0/P1/P3 up to 8 MHz. These are not guaranteed CPU-driven software toggle rates |
| GPIO tasks/events, GPIOTE | 2 units, 12 dedicated channels total | GPIOTE20: 8 channels for P1/P3; GPIOTE30: 4 channels for P0 | Triggered by input events or hardware tasks; P2 has no GPIOTE or SENSE wake-up support |
| UART / UARTE | 7 instances | UARTE00, 20, 21, 22, 23, 24, 30 | UARTE00: up to **4 Mbps**; the other 6: up to **1 Mbps**. Full-duplex operation and EasyDMA |
| SPI controller / SPIM | 7 instances | SPIM00, 20, 21, 22, 23, 24, 30 | SPIM00 clock: up to **32 MHz**; the other 6: up to **8 MHz** |
| SPI peripheral / SPIS | 7 selectable instances | SPIS00, 20, 21, 22, 23, 24, 30; shares the corresponding serial instance | Up to **8 Mbps** according to the current [SPIS electrical specifications](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/elspec.html-unique_1767930305), subject to controller timing requirements |
| I2C controller / TWIM | 6 instances | TWIM20, 21, 22, 23, 24, 30 | **100 / 400 kHz**. The [TWIM chapter](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/twim.html) also lists **1 MHz** support under specific pull-up resistor and bus capacitance conditions; verify support in the current driver |
| I2C target / TWIS | 6 selectable instances | TWIS20, 21, 22, 23, 24, 30; shares the corresponding serial instance | [TWIS](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/twis.html) supports **100 / 400 kHz** |
| USB 2.0 Device / USBHS | 1 instance | Native USB device controller | [USBHS](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/usbhs.html) supports **480 Mbps HS / 12 Mbps FS / 1.5 Mbps LS**; no USB Host or OTG support |
| sQSPI / MSPI SoftPeripheral | Hosted by 1 VPR00 coprocessor | FLPR / VPR SoftPeripheral, not a separate hardware QSPI controller | Determined by VPR firmware, clocks, and I/O timing; available frequencies depend on the SoftPeripheral implementation and board configuration |

UART/SPI counts and maximum rates are documented in the [official feature overview](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/keyfeatures_html5.html). GPIO port restrictions are described in [Nordic's GPIO port guide](https://academy.nordicsemi.com/courses/nrf54l-series-express-course/lessons/lesson-2-power-domains-event-system-and-gpio/topic/gpio-ports-and-pin-planning/). Exposed GPIO counts are 32 for QFN52, 40 for CSP61, and 66 for CSP98. Modules and product boards may make fewer pins available because of internal connections and existing assignments.

**Serial instance exclusivity:** UARTE, SPIM, SPIS, TWIM, and TWIS with the same instance number share registers and hardware resources. Each group can operate in only one mode at a time. Consequently, 7 UARTs, 7 SPI controllers, 7 SPI peripherals, and 6 I2C interfaces cannot all operate simultaneously. Group 00 supports UART/SPI; groups 20, 21, 22, 23, 24, and 30 support UART/SPI/I2C. See [shared resources](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/twim.html-concept_efd_mxp_xr).

sQSPI is not counted among these 7 serial groups, but still requires allocation of pins and coprocessor resources. Single-line SPI clock rate, four-line sQSPI data transfer, and display frame rate are different metrics and must not be treated as equivalent.

## 5.2 Audio, Analog, and Timing Resources

| Peripheral | Quantity | Instances / Channels | Rate, Clock, or Resolution |
| --- | --- | --- | --- |
| PDM digital microphone interface | 2 units, up to 2 audio channels each | PDM20 / PDM21; each unit shares a clock and data input for left/right microphones | [PDM](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/pdm.html) outputs **8 / 16 / 32 / 48 kHz, 16-bit PCM**. Microphone clocks: 768 kHz, 800 kHz, 1.024 / 1.28 / 1.536 / 2.048 / 2.56 / 3.072 MHz; select a valid clock/decimation-ratio combination |
| TDM / I2S audio interface | 1 full-duplex unit | TDM: up to 8 input/output slots per frame; I2S: mono or stereo | [TDM](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/tdm.html) supports **8 / 16 / 24 / 32-bit** samples. PCLK is 32 MHz and ACLK is 24 MHz; division generates the serial clock. Sample rate depends on slot count and slot width |
| PWM | 3 units, 4 channels each; 12 channels total | PWM20 / PWM21 / PWM22 | Counter clock: **125 kHz to 16 MHz**. Output frequency depends on the prescaler, COUNTERTOP, and counting mode. The 4 channels within each unit share a period but have independent duty cycles |
| SAADC | 1 unit, 8 programmable channels / external analog inputs | AIN0 to AIN7; channels share the converter | **10-bit at up to 2 MS/s**; oversampled modes: **12-bit at 125 kS/s and 14-bit at 62.5 kS/s**. Each channel cannot independently achieve 2 MS/s |
| COMP / LPCOMP comparator | 1 shared resource; select one mode | High-speed comparator or low-power comparator | Voltage threshold comparison; bus bit rate does not apply. Response time depends on mode and power configuration. LPCOMP supports low-power wake-up |
| QDEC quadrature decoder | 2 units | QDEC20 / QDEC21; each has A/B inputs and an optional LED output | Selectable [sample periods](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/qdec.html-register.sampleper?contentId=05SEcVN3~plqtagwMqZeNg) from **128 µs to 131072 µs**. These are sampling periods, not guaranteed maximum encoder speeds |
| General-purpose TIMER | 7 units, up to 32-bit | TIMER00, 10, 20, 21, 22, 23, 24 | Input clock: group 00 up to **128 MHz**, group 10 **32 MHz**, groups 20 to 24 **16 MHz**. The timer clock is further divided by `2^PRESCALER` |
| GRTC global real-time counter | 1 unit, 12 capture/compare channels | GRTC, with a 52-bit SYSCOUNTER | [GRTC](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/grtc.html) has **1 µs** resolution and a timebase available in System OFF. Timing accuracy depends on the clock source |
| WDT watchdog timer | 2 units | WDT30 / WDT31 | [WDT](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/wdt.html?contentId=DG7rvY9OV1uL_lvC730~_g) uses a **32.768 kHz** low-frequency clock; the reload value sets the timeout |
| On-chip TEMP sensor | 1 unit | TEMP | Task-triggered temperature measurement; bus rate does not apply. The application determines the measurement interval |

For audio, distinguish the **sample rate Fs** from the **serial bit clock BCLK**: `BCLK = Fs × slots per frame × bits per slot`. For example, 48 kHz stereo audio with 16-bit slots requires a 1.536 MHz BCLK. The current Codec platform implementation is limited to 16-bit samples, two slots, and sample rates up to 48 kHz. The public Codec API therefore does not expose every capability of the chip's TDM peripheral. See [TDM clock configuration](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/tdm.html-topic).

In PWM up-count mode, `f_out = 16 MHz / (2^PRESCALER × COUNTERTOP)`; up-and-down mode introduces another division by 2. COUNTERTOP ranges from 3 to 32767. Calculation from the register parameters gives a maximum output frequency of approximately 5.33 MHz in up-count mode, with very low duty-cycle resolution at that frequency. **16 MHz is the counter clock, not the PWM output frequency.** See the [PWM counter mechanism](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/pwm.html-concept_l3d_smw_nr?contentId=KDXXSBthqIDawSIiz9yuUg) and [COUNTERTOP specifications](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/pwm.html-register.countertop?contentId=WB9XzHphvzm9Aj07tUNZnA).

ADC rates and resolutions follow the [official feature overview](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/keyfeatures_html5.html). Multichannel scanning, oversampling, input source impedance, and acquisition time affect actual sampling throughput. TIMER, GRTC, and DMA resources may also be used by the kernel, wireless protocol stack, or drivers. Allocate resources according to the final configuration rather than assuming the total hardware count is available to the application.

## 5.3 Wireless, NFC, and On-chip Acceleration

| Resource | Quantity | Rates or Capabilities |
| --- | --- | --- |
| RADIO 2.4 GHz multiprotocol transceiver | 1 shared radio | Bluetooth LE: **1 / 2 Mbps and LE Coded 125 / 500 kbps**; IEEE 802.15.4: **250 kbps**; proprietary GFSK: **1 / 2 / 4 Mbps**. Protocol coexistence requires scheduling; these are not independent radios |
| NFCT NFC-A tag interface | 1 instance | **13.56 MHz** carrier, **106 kbps**; NFC-A listening/tag functionality, not an NFC reader |
| CRACEN / KMU | 1 unit each | Cryptographic acceleration, random numbers, and key management. Throughput depends on algorithm, data length, and driver; there is no single serial-style rate |
| Axon NPU | 1 unit, specific to nRF54LM20B | Neural network inference acceleration; performance depends on the model and software stack. The current SDK has no standalone demonstration |
| VPR RISC-V coprocessor | 1 core | Up to **128 MHz**; hosts SoftPeripherals such as sQSPI |

See the [RADIO specifications](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/radio.html) for wireless rates, the [official feature overview](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/keyfeatures_html5.html) for coprocessor and NPU capabilities, and the [NFCT specifications](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/nfct.html?contentId=iXd6MHh0eHVQabPZ3L19Xw) for NFC parameters. These are chip capabilities; usable protocols and features depend on the NCS software stack, board RF design, and application configuration.

Enabled peripherals, rates, power supplies, and pin assignments for each board are maintained in its example documentation under [examples/](examples/).

# 6 Development Environment and Example Entry Points

## 6.1 Environment and Dependencies

The current environment script targets **Linux x86_64 / Windows WSL2 with Ubuntu**. Windows users run the project scripts in WSL's Bash environment.

| Dependency | Current Baseline or Purpose |
| --- | --- |
| nRF Connect SDK | Project version identifier: `v3.4.0`; a complete west workspace is required |
| Nordic toolchain | Default bundle ID in the environment script: `fbf7391cab` |
| Python environment | Matching Python 3.12 virtual environment and the dependencies required by NCS |
| west, CMake, Ninja | Workspace management, configuration, building, and flashing |
| Git, Bash, GNU Make | Source control, scripts, and shortcut commands |
| nRF Util / J-Link | Flashing and debugging tools required by the selected runner |

An installed environment should have a layout similar to:

```text
~/ncs/
├── v3.4.0/
│   ├── .west/
│   ├── nrf/
│   ├── zephyr/
│   ├── nrfxlib/
│   ├── modules/
│   └── bootloader/
└── toolchains/fbf7391cab/

~/zephyrproject/
├── .venv/
└── open_sdk/
```

See [NCS dependency documentation](component/basePkg/ncs/README.md) for the full layout and path definitions, and [build environment and dependency installation](rules/BUILD_ENVIRONMENT.md) for setup instructions. The latter includes historical example information; refer to this README and the actual directories for the current scope.

The environment documentation records nrf baseline commit `99553055607b2e9885fbc80ccd11fa9da81c2df0` and Zephyr baseline commit `bf801e4e3d19e1ffa76164346480cb7734dd2800`. Check the actual commits when reproducing the environment; installation directory names alone do not establish dependency equivalence.

With matching dependencies already installed, run the following from the SDK root:

```bash
export OPENSDK_ROOT="$PWD"
export NCS_VERSION="v3.4.0"
export NCS_BASE="$HOME/ncs/v3.4.0"
export TOOLCHAIN_BASE="$HOME/ncs/toolchains/fbf7391cab"
export VENV_DIR="$OPENSDK_ROOT/../.venv"

# Load and check the environment; does not install or upgrade dependencies
source "$OPENSDK_ROOT/tools/build/environment.sh"
"$VENV_DIR/bin/python" -m west --version
```

`NCS_BASE` points to the complete NCS workspace root, `TOOLCHAIN_BASE` to the entire toolchain bundle, and `VENV_DIR` to the Python virtual environment.

## 6.2 Application Configuration

nRF54LM20B applications use NCS/Zephyr's CMake, Kconfig, and devicetree mechanisms. Applications explicitly integrate common components; the SDK does not impose the same pins, external devices, power arrangements, or log output ports on every application.

| File / Directory | Responsibility |
| --- | --- |
| `CMakeLists.txt` | Select sources, include paths, and required common components |
| `Kconfig` | Define configurable features, parameter ranges, and defaults |
| `prj.conf` | Select the application's enabled features and parameter values |
| `boards/` | Describe target board pins, buses, and device connections |
| `src/` | Implement the application entry point, business logic, and necessary board integration |
| `doc/` or the example README | Document application dependencies, build instructions, wiring, and verification procedures |

Applications using the shared startup entry point provide `int user_main(void)`. Applications providing their own `main()` must avoid linking `component/kernel/core/main.c` a second time.

## 6.3 Building and Flashing

Choose an example for the intended hardware under [examples/](examples/). Follow its documentation to confirm the target board and the completeness of source files, resources, configuration files, and script dependencies before running its build and flash entry points.

`build.sh`, `download.sh`, and the root Makefile are build wrappers; NCS/Zephyr performs the actual compilation. Script arguments, default build directories, probe selection, and feature overrides are defined by each example's documentation. Projects still being reorganized, or containing placeholders only, are not considered directly runnable examples.

CMake command-line `CONFIG_...` overrides may remain in the build cache. After changing configuration, target microcontroller, or toolchain, reconfigure or perform a clean build as required by the build tools. Old build caches and historical images do not prove that the current source tree can be rebuilt.

## 6.4 Build Outputs

Local build outputs belong under `gccout/`, with the specific subdirectory selected by the application or script. A typical single-image Zephyr build contains:

```text
gccout/<example>/<ncs-version>/<build-directory>/
├── CMakeCache.txt
└── zephyr/
    ├── zephyr.hex                 # Flashing image
    ├── zephyr.elf                 # Debugging and link analysis
    ├── .config                    # Final Kconfig configuration
    └── zephyr.dts                 # Final devicetree
```

Other outputs depend on the build configuration. Manage source code, build caches, and release images separately; `gccout/` is excluded from source control. For multi-image applications or applications with update support, select the complete image set required by the build scheme. A regular application image must not be treated directly as an OTA package.

## 6.5 Debugging and Logging

Debug interfaces, target power supplies, interface voltage levels, and probe wiring depend on the hardware. Their operating instructions belong in the corresponding example. Before flashing, confirm that the target model, board configuration, and image source match.

`liot_log` provides the common logging API. `liot_cdc_acm` and its Zephyr platform port provide CDC ACM communication. See the [CDC ACM integration guide](component/driver/cdc_acm/README.md) for APIs, queues, connection behavior, and DTR handling. Application configuration selects log ports, levels, and backends such as RTT/UART.

Accessing USB probes from WSL requires USB forwarding and appropriate permissions. Follow [Microsoft's WSL USB guide](https://learn.microsoft.com/en-us/windows/wsl/connect-usb) and the existing environment documentation for setup.

# 7 Project Conventions and Documentation

## 7.1 Development Conventions

Common code belongs in `component/`. Board power policies, pages, image assets, and application workflows belong in example directories. Integrate new devices into the public API, device driver, and platform port according to their actual responsibilities. Pure software services do not require an additional hardware layer.

- Put pins, bus instances, device addresses, and power connections in devicetree overlays.
- Define feature options and parameter ranges in Kconfig, example settings in `prj.conf`, and source selection in CMake.
- Use consistent naming in project-owned C code, with module prefixes matching their files. Place opening braces for control statements on a new line.
- Use Doxygen comments in public headers to document parameter direction, units, return values, threading restrictions, buffer ownership, and other interface contracts.
- Update build references, scripts, and documentation when moving files. Check the actual changes before committing; do not treat old build results as current verification.

Detailed rules are linked below.

## 7.2 Existing Documentation

| Document | Contents and Current Status |
| --- | --- |
| [NCS dependencies](component/basePkg/ncs/README.md) | Installation layout, toolchain, virtual environment, and path variables |
| [Project introduction and directory conventions](rules/PROJECT_GUIDE.md) | Layering, component responsibilities, and configuration conventions; entries for removed examples require updates |
| [Git commit rules](rules/GIT_COMMIT_RULES.md) | Commit scope, message format, and review requirements |
| [Build environment and dependency installation](rules/BUILD_ENVIRONMENT.md) | Environment setup and fixed dependency baselines; historical project commands require updates |
| [CDC ACM integration](component/driver/cdc_acm/README.md) | General communication, logging layers, queues, and connection behavior |
| [BADGE audio recorder](examples/L-BT05M2A0-N-BADGE/demo/audio_recorder/README.md) | 15-second RAM capture, Flash history, playback, and deletion |
| [Codec component](component/driver/codec/README.md) | Audio APIs, platform restrictions, provenance, and historical verification environments |

## 7.3 Commit and Release Records

The following files in `docs/` maintain commit conventions, user-facing SDK changes, and exported Git history. Unreleased changes in the changelog do not constitute a published SDK release:

| File | Contents |
| --- | --- |
| [COMMIT_CONVENTION.md](docs/COMMIT_CONVENTION.md) | Commit message format, change types, and examples |
| [CHANGELOG.md](docs/CHANGELOG.md) | Features, fixes, and compatibility changes for each release |
| [commit_history.txt](docs/commit_history.txt) | Commit history exported as needed for releases |

# 8 Example Organization and Verification

Board applications belong under [examples/](examples/), organized as `examples/<board>/demo/<example>/`. Each example directory maintains its hardware model, external devices, pin assignments and power supplies, operating procedures, configuration parameters, build/flash commands, and test points.

The on-chip resource tables in this SDK guide describe nRF54LM20B capabilities. Application support for a feature is determined by component interfaces and example documentation. When adding or porting an application, check source dependencies, CMake, Kconfig, devicetree, resource files, and platform interfaces together.

Verification records should identify the source version, NCS/toolchain, build configuration, and checks actually performed. Distinguish compilation checks, software logic verification, and hardware verification. Historical results do not automatically cover later directory reorganizations or code changes.

# 9 Tools

The repository currently contains the following tools and rules:

| Path | Current Purpose |
| --- | --- |
| `tools/build/environment.sh` | Select and check NCS, the toolchain, and the virtual environment; set build environment variables |
| `tools/precfg/` | Empty placeholder without a configuration generator; current configuration uses devicetree and Kconfig |
| `tools/toolchain/` | Local installation placeholder; no need to copy the toolchain here when using an external installation |
| `rules/ncs_kconfig_cache.cmake` | Remove specific invalid NCS-derived configuration cache entries |
| Example `build.sh` / `download.sh` | Build and flash entry points; shared dependencies still require migration |

Common build, flash, and firmware release archiving tools have not yet been moved into `tools/`. Future release archives should include the actual images, board model, version, source commit, dependency baselines, and checksums. No automated packaging script currently implements this workflow.

Install west, CMake, Ninja, nRF Util, J-Link, and serial terminals externally as required by the development environment. Do not duplicate the NCS installation, toolchain, or Python virtual environment in this SDK source repository.

# 10 Licensing

This SDK includes Lierda-developed code, Nordic/NCS components, and third-party code. License conditions are defined by individual file copyright headers, component licenses, and formal delivery agreements. This README does not grant a new repository-wide license or replace the license files supplied with components.

| Content | Applicable Terms |
| --- | --- |
| Lierda-developed components | Source copyright headers and Lierda's official release license terms |
| NCS, Zephyr, and Nordic components | Their respective licenses and applicable conditions |
| LVGL | [MIT License](component/thirdparty/lvgl/LICENCE.txt) |
| libmad | Source files declare GPL v2 or later; see the [license text](component/thirdparty/mp3/libmad-0.15.1b/COPYING) and component copyright headers |
| Other ported or third-party code | Retain original copyright notices, licenses, and provenance |

Before distributing combined firmware that enables libmad, confirm the applicable licensing terms and source-distribution obligations. Compiling it into a static library does not automatically change its license. When delivering precompiled Lierda components, also provide public headers, version and ABI/toolchain requirements, license information, and the necessary third-party notices.
