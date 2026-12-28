# BADGE power self-test

[中文](README.md) · **English**

This demo runs a single no-load power check on the L-BT05M2A0-N-BADGE. The M20B reads the nPM1300 over I2C30 and reports sample details and the final result on SEGGER RTT channel 0. The test runs once after power-up or reset. The main thread then exits and the system idles.

A battery alone is sufficient for normal operation. No SIM, antenna, USB data cable or host command is required. Use J-Link to view RTT output. **A pass means only that the static readings met the startup criteria during this sample window.** The test does not assess cellular transmit peaks, transient voltage drops or battery capacity.

## Run the test

1. Run `.\build.ps1` in this directory. The defaults are Windows, NCS v3.4.0 and toolchain `dcbdc366a1`. Use `-NcsBase`, `-ToolchainBase` and `-BuildDir` to override the paths.
2. Manually flash **`zephyr.hex`** from `gccout/badge_power_self_test/zephyr/` under the source repository root. Keep `zephyr.elf` from the same build. **Flashing replaces the current application. A full-chip erase also removes other data.**
3. Monitor RTT channel 0 during startup. With stable power, the result usually appears after about 2.5 seconds. If the power source changes or a check needs to be repeated, wait for the final result line. To observe a battery-only cold start, let the board start independently, keep it powered and then attach J-Link to read the result. Do not reset it first.

The demo uses the `nrf54lm20dk/nrf54lm20b/cpuapp` target with BADGE-specific settings. At startup it drives P0.04 low and disconnects the UART functions on P1.26/P1.25. It accesses address `0x6B` only through I2C30 (SCL P0.06, SDA P0.07, 100 kHz). Writes are limited to starting sample tasks and clearing completion events. The firmware leaves charging, current limits and regulator settings unchanged. It does not write to nonvolatile storage or start cellular, LCD, touch, audio, external sensor, Bluetooth or USB data services.

## Read the result

Run [read_result.py](read_result.py) in this directory with Python 3, the SEGGER J-Link driver and the ELF from the same build. Close any other tool using the probe. Supply the actual probe serial number and use a new log path for each capture.

```powershell
# Read the existing buffer without resetting. It may contain an earlier boot.
$sn = Read-Host 'Enter the J-Link serial number'
python .\read_result.py --serial $sn --output .\logs\battery.txt

# Only reset after confirming the target runs this self-test and reset is authorized.
# This clears the previous RTT buffer before restarting.
python .\read_result.py --serial $sn --reset --output .\logs\new-run.txt

# Parse a saved UTF-8 RTT log offline without connecting to a device.
python .\read_result.py --log .\logs\battery.txt
```

Live capture lasts 10 seconds. The tool uses `arm-zephyr-eabi-nm` to extract `_SEGGER_RTT` from the ELF. Use `--elf`, `--nm` and `--dll` to specify the corresponding files. The default DLL is `C:\Program Files\SEGGER\Flasher_V938a\JLink_x64.dll`. For manual viewing in VS Code, select M33 and channel 0 and use the address from the matching ELF. If another terminal has already consumed the buffer, the tool may not recover the complete result.

| Exit code | Meaning | Next step |
| --- | --- | --- |
| 0 | `PASS` after five consecutive qualifying sample sets | Record the result. |
| 1 | `FAIL` reported by the device | Check STAGE, RC and the preceding details in the same log. |
| 2 | Inconclusive | Check the probe, ELF, arguments and raw log for missing, truncated or duplicate output. |

The tool prints the single result line to standard output and diagnostics to standard error. It saves the raw details to the file specified by `--output`. Without `--reset` the tool does not restart the board, so reading a result alone cannot establish that a new test ran. The reader never flashes, erases or recovers a device.

## Output format

Each run begins with `POWER_SELF_TEST BEGIN`. A complete sample reports an increasing N, VBAT/VSYS/VBUS in mV, TEMP/STOP (die temperature and charge cutoff threshold in m°C), VBUS_STATUS, DIE, CHG, ERR, RC and a verdict in Chinese. An incomplete sample reports only the failed step and error code. These are examples from two separate runs.

```text
POWER_SELF_TEST RESULT=PASS RC=0 STAGE=OK VALID=5 RETRIES=0
POWER_SELF_TEST RESULT=FAIL RC=-11 STAGE=CHECK VALID=0 RETRIES=2
```

`VALID` counts consecutive qualifying sample sets in the current window. `RETRIES` counts only repeated checks for conflicting status in complete samples. It excludes resampling after a USB presence change or a voltage rise. On failure, `RC` is a negative errno value. Interpret it together with `STAGE` and the preceding diagnostic lines.

| STAGE | Meaning |
| --- | --- |
| OK | Five sample sets passed and both voltage spreads were within limits. |
| GPIO | The cellular power control pin could not be initialized to keep the modem off. |
| BUS | I2C30 was not ready. |
| READ | PMIC communication, ADC mode selection or a register read failed, or a conversion timed out. |
| CHECK | Voltage, temperature or charging status failed a check, or a status conflict persisted after retries. |
| SPREAD | Voltage fell too far or kept falling (`-EAGAIN`), or the stability window ended before five sample sets qualified (`-ETIMEDOUT`). |

## Pass and fail criteria

- Wait 2 seconds after power-up, then collect 5 consecutive sample sets within a 5-second stability window, waiting 100 ms between sets. Each set checks VSYS (3500–5350 mV) before VBAT (3600–4250 mV). An out-of-range reading ends the test immediately. Unmeasured channels have no placeholder values.
- The spread on each rail must be ≤100 mV. If the USB presence bit changes or either rail rises more than 100 mV above its window minimum, discard the previous window and the triggering set. Wait 500 ms before sampling again. Fail if either rail drops more than 100 mV from its window peak, or if five sets show no rebound, at least three declines and a cumulative drop ≥50 mV.
- On battery power, residual VBUS voltage is acceptable when USB is absent, status is `0x0C` and VBUS is below 3600 mV. With USB present, a matching undervoltage flag and low reading produce `USB_WEAK`. The main rails and all other checks must still pass. VBUS ≥5500 mV, or USB present with only the overvoltage flag set, blocks startup immediately.
- Block startup if the die temperature reaches the charge cutoff threshold or 110 °C, charging pauses due to overheating, or a severe charging fault occurs. A latched charge timeout alone (`ERR=0x20`) permits the test to continue only after rechecking the supply, temperature and NTC hot/cold status. The fault record remains intact.
- If a complete sample shows conflicting temperature or USB status, retry at most 2 times and restart the count of 5 consecutive sets. The completion event timeout is 20 ms per channel. A read failure ends the test immediately.
- The build uses the adjacent CAT1 demo's [startup sampling and stability checks](../cat1_ppp_websocket/src/ws_supply.h) and [PMIC registers and conversions](../cat1_ppp_websocket/src/badge_pmic.h). Live reads reuse its [RTT capture tool](../cat1_ppp_websocket/tests/capture_rtt.py). Keep the relative directory structure intact. The self-test firmware does not link the CAT1 session or power control code.
