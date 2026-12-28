# BADGE three-axis accelerometer monitor

[中文](README.md) · **English**

The M20B reads one three-axis acceleration sample from the DA228EC every 100 ms. The LCD displays X, Y and Z in real time, and the onboard USB Type-C virtual serial port reports the same sample. Both outputs use the sensor's coordinate system and express acceleration in mg.

## Hardware

This demo runs on the L-BT05M2A0-N-BADGE V01. The DA228EC connects to the M20B over I²C21 at the 7-bit address `0x27`, with SDA on P1.02 and SCL on P1.07. The sensor uses a ±2 g range, an internal sampling rate of 15.63 Hz and an on-chip bandwidth of approximately 3.9 Hz. The LCD uses the onboard GC9B72 controller. CON1 provides a USB CDC ACM virtual serial port. See the [board pinout](../../board_doc/LM20B_PERIPHERAL_PINOUT.md).

## Build and flash

The Windows build uses nRF Connect SDK (NCS) v3.4.0 and toolchain `dcbdc366a1`. Connect J-Link and run the following commands from this directory in PowerShell. Replace the placeholder with the probe's serial number. **The flash script erases the entire chip, programs the firmware, verifies it and resets the board.** See the [Windows build environment](../../../../rules/BUILD_ENVIRONMENT_WINDOWS.md).

```powershell
.\build.ps1
.\flash.ps1 -SerialNumber '<J-Link serial number>'
```

The default firmware image is `gccout/badge_accel_monitor/zephyr/zephyr.hex` under the source repository root. Both scripts accept `-NcsBase` and `-ToolchainBase` to override the installation paths.

## Operation and serial output

1. At power-up, the LCD automatically opens the three-axis display. As long as the board has power, the LCD can show readings without a computer.
2. Connect CON1 to the computer with a USB data cable and open the enumerated CDC ACM port. Set the terminal to 115200 baud, 8N1 and no flow control. Assert DTR to start receiving data.
3. During steady operation, expect about 10 lines per second. Each line ends with CRLF. The data fields are signed integers in X, Y, Z order, expressed in mg.

| Serial record | Meaning |
| --- | --- |
| `ACC,12,-34,998` | A valid sample with X = 12 mg, Y = −34 mg and Z = 998 mg |
| `ERR,INIT` | Sensor initialization failed. |
| `ERR,READ` | The sensor sample could not be read. |

The LCD shows `--` while waiting for valid data or after a sampling failure. When sampling resumes, both the LCD and the serial port report the current sample. Startup and driver diagnostics are available over RTT.
