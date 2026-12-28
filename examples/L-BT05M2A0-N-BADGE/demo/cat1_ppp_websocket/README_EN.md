# M20B CAT1 PPP and WebSocket demo

[中文](README.md) · **English**

The M20B on the BADGE board uses PPP over a serial link to a CAT1 modem. It connects to a `ws://` service and sends one UTF-8 text message, which defaults to `12345` (5 bytes). The demo runs at most once per boot. After sending the complete message, it closes WebSocket, TCP and PPP. Once the UART returns to AT mode and the modem responds, the firmware keeps CAT1 powered and checks signal strength and network registration every 5 seconds. It does not wait for an echo. It does not automatically redial or resend. WebSocket traffic is in plain text with no TLS encryption.

## Before power-up

1. With power disconnected, install a SIM with data service and connect the main LTE antenna. Use a protected single-cell battery capable of supplying peak cellular transmit current. Do not rely on USB power alone.
2. Check that the modem supports `AT+ECICCID`, `AT+CSQ` and `AT+CEREG?`. On failure before monitoring starts, the shutdown sequence uses `AT+QPOWD=1` and waits for `POWERED DOWN`. The M20B keeps running, so you can connect USB at any time to view logs from this boot.
3. Verify the server address, port, path and optional request header. After startup the device automatically tries to connect to the configured service.

| BADGE interface | Configuration |
| --- | --- |
| CAT1 serial port | UARTE21, M20B TX=P1.26, RX=P1.25, default 115200 baud, 8N1, no flow control |
| Cellular supply | P0.04, active high. By default the firmware waits 2000 ms after enabling power before initializing the UART. |
| Power management | nPM1300 on I2C30, SCL=P0.06, SDA=P0.07, address `0x6B` |
| Diagnostics | CON1 USB CDC virtual serial port and SEGGER RTT channel 0 are both enabled. UART21 is reserved for AT commands and PPP. |

## Service and serial settings

The server address, message, timeouts and optional HTTP header are build-time settings. See [Kconfig](Kconfig) for defaults. Override the following options in [prj.conf](prj.conf).

| Option | Purpose |
| --- | --- |
| `CONFIG_BADGE_WS_HOST`, `CONFIG_BADGE_WS_PORT`, `CONFIG_BADGE_WS_PATH` | WebSocket endpoint |
| `CONFIG_BADGE_WS_TEXT` | UTF-8 message, default `12345` |
| `CONFIG_BADGE_WS_TIMEOUT_MS` | Timeout for TCP connection, WebSocket handshake and send operations, default 10000 ms |
| `CONFIG_NET_SOCKETS_DNS_TIMEOUT` | Total DNS lookup timeout, set to 10000 ms in this demo |
| `CONFIG_NET_SOCKETS_DNS_BACKOFF_INTERVAL` | The first DNS wait lasts 2000 ms. If there is no response, Zephyr retries with exponential backoff within the remaining time. DNS retries do not redial or resend the application message. |
| `CONFIG_BADGE_WS_EXTRA_HEADER` | Optional HTTP request header, empty by default |
| `CONFIG_BADGE_MODEM_BAUDRATE`, `CONFIG_BADGE_MODEM_POWER_SETTLE_MS` | Host UART baud rate and cellular supply settling time |

## BADGE power protection

| Stage | Firmware behavior |
| --- | --- |
| Startup | Drive P0.04 low first and defer UART initialization. After an abnormal reset, run only power diagnostics and keep CAT1 off for this boot. If EN or the PMIC is unavailable, stop the session and report an error. |
| Self-test | Wait 2 seconds, then collect 5 consecutive stable sample sets within 5 seconds, waiting 100 ms between sets. VBAT must be 3600–4250 mV and VSYS 3500–5350 mV, with a spread ≤100 mV on each rail. Block power-up if either rail drops more than 100 mV from its window peak, or if five sets show no rebound, at least three declines and a cumulative drop ≥50 mV. |
| Supply changes during startup | If the USB presence bit changes or either rail rises more than 100 mV above its minimum in the same window, keep CAT1 off and wait 500 ms before restarting sample collection. Skip the triggering set. The overall self-test deadline still applies. |
| USB diagnostics | Battery-only operation requires no USB connection. VBUS may be nonzero when USB is absent, status is `0x0C` and VBUS is below 3600 mV. With USB present, a matching undervoltage flag and low reading produce `USB_WEAK`. The session may continue if the main rails are healthy. VBUS ≥5500 mV, or USB present with only the overvoltage flag set, triggers protection. |
| Temperature and faults | Block operation immediately if the die temperature reaches the charge cutoff threshold or 110 °C, charging pauses due to overheating, critical sampling fails or a severe charging error occurs. For a latched charge timeout alone (`ERR=0x20`), recheck voltage, temperature and NTC hot/cold status. The firmware does not automatically clear the fault. |
| Rechecks | During startup, retry conflicting temperature or USB status in a complete sample at most 2 times and restart the count. During operation, only conflicting USB status allows up to 2 quick rechecks. A persistent conflict triggers protection. A main rail outside its limits triggers protection immediately. |
| Power-up and operation | Assert EN at most once after the reset checks and self-test pass. Measure VSYS before VBAT, targeting a 15 ms cycle. Run a full check about every 100 ms and report every 5 seconds. If either rail falls below 3400 mV or exceeds its upper limit, a serious fault occurs or the continuous power limit expires before signal monitoring starts, isolate the UART, drive EN low and stop without redialing. The M20B keeps running and retains the logs. |
| Failure before monitoring | If power conditions permit, release WebSocket, TCP and PPP. After the serial port returns to AT mode, request modem shutdown. Wait up to 65 seconds for `POWERED DOWN`. An `OK` response alone does not confirm shutdown. The firmware cuts CAT1 power even if confirmation fails, which can cause the modem to lose unsaved data. |

**The M20B stays powered.** Normal completion, blocked startup and runtime protection all leave the host powered and do not initiate a reset. The host continues scheduling tasks while monitoring the network after transmission. If the session fails, the host keeps emitting heartbeats. Protection state resides only in RAM. The firmware reads and writes no Flash markers, so no historical marker needs clearing. After correcting the fault, a normal cold start runs the self-test again. Do not reset the board or interrupt power during cellular operation.

**Reset and wake-up.** A software reset (`0x02`) or wake from low power (`0x80`) still requires a full power self-test. The `debug` field is for diagnostics only. A watchdog reset, CPU lockup, other abnormal reset bit or unknown bit blocks CAT1 power for this boot. Each reset triggers a fresh assessment.

**Continuous power limit.** Set `CONFIG_BADGE_MODEM_MAX_ON_S` in `prj.conf` and rebuild. The value is in seconds, defaults to 600 and must be greater than 0. The log field `max_on_s` shows the effective value. The limit applies during network search, data transfer, UART handover and shutdown after a failure. At the limit the firmware reports `CAT1_ON_TIMEOUT`, isolates the UART and turns off CAT1 while the M20B continues running. Once signal monitoring starts successfully, the time limit is disabled until power loss or a protection trip. Voltage, temperature and fault checks remain active throughout. Staying registered increases power consumption.

These protection thresholds are initial engineering values. PMIC samples cannot directly capture instantaneous waveforms at M20B test point TP9 or modem test point TP14. Hardware overcurrent, short-circuit and undervoltage protection remain necessary.

## Build and flash

The Windows build uses NCS v3.4.0. By default the scripts load the SDK from `C:/ncs/v3.4.0` and the toolchain from `C:/ncs/toolchains/dcbdc366a1`. Use `-NcsBase` and `-ToolchainBase` to override the installation paths. Add Clang to `PATH` to run the host tests.

In this demo directory, run `.\tests\run.ps1` to check log buffering, power decisions and the single session. Run `.\build.ps1` to build the unified BADGE image with the power self-test, USB logging and RTT enabled by default. In Programmer, manually flash **`gccout/badge_cat1_ws_usb/zephyr/zephyr.hex`** from the source repository root. Keep `zephyr.elf` from the same build to determine the RTT address.

Alternatively, replace the placeholder below with the actual probe serial number and run the flash script. **The script erases the entire chip, including all programs and data, then programs, verifies and resets the target.**

```powershell
.\flash.ps1 -SerialNumber '<J-Link serial number>'
```

For the reference DK, build separately with `.\build.ps1 -ReferenceDk`. The output directory is `gccout/badge_cat1_ws_dk`. This configuration uses an externally powered modem and skips BADGE power protection. UARTE00 runs at 3 Mbaud with TX on P2.08 and RX on P2.07.

## View logs through the onboard USB Type-C port

1. Flash the BADGE firmware. To observe a battery-only startup, attach the SIM and antenna as described above, disconnect the debugger and USB, then cold-start the board on battery power. The board can run its self-test and connect without waiting for a computer.
2. Connecting USB changes the supply conditions. Connect CON1 at startup or, with the M20B still running, when battery power is stable. Once signal monitoring starts, the board keeps the cellular supply on.
3. Open the new COM port listed in Device Manager. The application emits English ASCII logs. Select UTF-8, 115200 baud, 8N1 and no flow control. **Assert DTR.** The baud rate is only a terminal setting. Logs replay in device uptime order and then continue live. Close and reopen the port and assert DTR again to replay without redialing or resending. The port accepts no control commands.
4. The buffer retains the first 16 KiB from this boot and the most recent 48 KiB that follow. The message `older data omitted` means the middle section has been overwritten. Power loss or reset clears the buffer. If no output appears, check the firmware directory, data cable, COM port and DTR.

## Signal logs while registered on the network

After the SIM becomes ready, the firmware queries the ICCID once. The full identifier appears only in the logs. The fixed upload message does not include it. **Redact the ICCID before sharing CON1 or RTT logs.** A repeated device timestamp may indicate USB log replay.

| Example or keyword | Meaning |
| --- | --- |
| `CAT1 ICCID=<card number>` | The query succeeded. On failure, `CAT1 ICCID unavailable rc=...` appears and the modem proceeds with registration and dialing. |
| `CAT1 signal pre_dial` | One sample after registration and before dialing. |
| `Text sent, releasing PPP` | The local send completed and the data connection is closing. Verify receipt separately on the server. |
| `CAT1 AT monitor active: interval_ms=5000 power_timeout=off protection=on` | The UART has returned to AT mode. Only the overall time limit is disabled. Power protection remains active. |
| `CAT1 signal monitor CSQ=22 RSSI=-69dBm BER=0 csq_rc=0 CEREG=1 state=registered` | Example readings. The first sample is immediate, followed by one every 5 seconds. CEREG values 1 and 5 indicate registration. Other valid states display as unregistered. A negative query error code means the state is unknown. |

CSQ values 0 and 31 display as the bounds ≤−113 dBm and ≥−51 dBm respectively. A value of 99 means unknown. Failed queries never reuse stale readings. A single loss of registration does not trigger another upload. The reference DK retains its original single-send behavior.

## Operation and acceptance checks

**The monitoring version passed its board test on 2026-12-23.** The device logged the full ICCID once and took one pre-dial sample. The user confirmed that the server received the fixed message. PPP and L4 disconnects after transmission were expected. AT then returned OK and monitoring began. Device timestamps showed 16 samples over about 75 seconds at roughly 5-second intervals, all reporting `CSQ=31`, `RSSI>=-51dBm` and `CEREG=1`. Monitoring beyond 600 seconds, recovery after network loss and shutdown on a protection trip still need board tests.

**The earlier DNS version passed a battery-only reporting test on 2026-12-22.** After PPP connected, the first DNS lookup took 65 ms, the WebSocket handshake succeeded and the server confirmed receipt. The M20B continued to emit heartbeats after modem shutdown and removal of CAT1 power. The 65 ms value applies to that run. Timeout retries on a weak network still need a board test.

You can also view SEGGER RTT channel 0 once the flashing tool releases the probe. To use [capture_rtt.py](tests/capture_rtt.py), run the toolchain's `arm-zephyr-eabi-nm` on the matching `zephyr.elf` to find `_SEGGER_RTT`. Replace both placeholders below. If necessary, pass the local path to `JLink_x64.dll` with `--dll`.

```powershell
python .\tests\capture_rtt.py --serial '<probe serial number>' --address '0x<RTT address>' --seconds 240 --output .\startup-rtt.txt
```

The command reads existing output without initiating a reset. Add `--reset` only if you have confirmed the cellular supply is off and a restart is necessary.

| Check | Expected observation |
| --- | --- |
| Startup and registration | `Power check passed` and `CAT1 EN on`, followed by valid AT responses, SIM readiness and successful network registration. |
| DNS | `PPP DNS server` shows the active DNS address for the current PPP interface. The `elapsed_ms` field after `DNS resolved` or `DNS failed` includes internal retries. On failure the firmware retains the resolver error code and closes PPP. |
| PPP and send | Look for `PPP phase running`, `L4 connected`, an IPv4 address and `WebSocket handshake OK`. The firmware closes PPP after sending, so `L4 disconnected` also appears on a normal exit. |
| Monitoring started | After releasing the data connection, the device reports `CAT1 AT monitor active` without issuing QPOWD or deasserting EN. Check the 5-second interval, recovery after network loss, operation beyond 600 seconds and receipt of exactly one message on the server. |
| Failure before monitoring | If protection has not tripped and AT is available, check for `POWERED DOWN`, `EN off rc=0` and `module shutdown confirmed=1`. The firmware does not take over the UART before handover completes. |
| Protection | `RESET_BLOCKED` indicates that the reset cause prevents CAT1 startup. `POWER_CHECK_FAILED` means the self-test failed. `POWER TRIP` indicates runtime protection. Check `reason`, `rc` and the result of turning EN off. |
| Server receipt | Verify on the server that the received text matches `CONFIG_BADGE_WS_TEXT`. The default is `12345`. |
| Host operation | The board reports `M20B alive` when monitoring starts or the session fails or is blocked, then every 30 seconds. Check that `uptime_s` increases. The field `session_rc` holds the session return code and `power_rc` holds the first runtime monitoring fault code. If startup was blocked, `power_rc=0` alone cannot establish that the self-test passed. |

If startup is blocked, first check the reset cause and debug status. Then review VBAT, VSYS, VBUS, die temperature, charge cutoff threshold, DIE, CHG, ERR and the reported reason. If the session fails, start with the first error in the log.

`PPP DNS snapshot busy` means the server list was temporarily unavailable. `PPP DNS: no active IPv4 server` means no active IPv4 DNS server was found for this interface at that instant. Both cases still proceed to a lookup. For `DNS failed: -101`, check the elapsed time against the lookup deadline. A subsequent `Session failed: -118` is the session layer's return value for the same DNS failure.
