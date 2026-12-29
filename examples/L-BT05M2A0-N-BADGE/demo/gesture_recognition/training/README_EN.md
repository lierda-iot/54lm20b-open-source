# BADGE three-axis training data firmware

[中文](README.md) · **English**

The M20B reads the onboard DA228EC over I²C21 and collects one X, Y, Z acceleration sample every 10 ms. The sensor uses a ±4 g range, a 125 Hz internal sampling rate and an on-chip bandwidth of approximately 31.25 Hz. Record and label samples over BLE with the [Windows training app](../training_host/README_EN.md), or capture raw samples over the USB virtual serial port on CON1.

## Grip and reconnection

Use the [fixed dial](../README_EN.md#dial-orientation-and-bluetooth) to check orientation and maintain a consistent grip throughout collection. If the training and application firmware show different dial orientations, follow the physical orientation of the board. When collecting from `BADGE-GESTURE-XXXX`, advertising and connection transmit power are both set to +8 dBm. The device resumes advertising after a disconnect. Reconnect, start a new session and label the interrupted movement again. The two recordings are stored separately.

## Build and flash

Use **nRF Connect SDK v3.4.0**. Training firmware requires no Edge AI Add-on. The Windows build script defaults to the matching `dcbdc366a1` toolchain. Open the training directory in PowerShell and build the firmware. Connect J-Link and replace the placeholder with the probe's serial number. **The flash script erases the entire chip, programs the image, verifies it and resets the board.** See [Windows build environment](../../../../../rules/BUILD_ENVIRONMENT_WINDOWS.md).

~~~powershell
.\build.ps1
.\flash.ps1 -SerialNumber '<J-Link serial number>'
~~~

The default image is `gccout/badge_gesture_training/zephyr/zephyr.hex` under the source repository root.

## USB capture and replay

Connect a USB data cable to CON1 and find the enumerated port in Windows. Set the terminal to 115200 baud, 8N1 and no flow control. Assert DTR to start streaming. Each ASCII line ends with CRLF. In `DATA,100,1000,12,-34,998` the values are the sample slot number, device time in ms and X/Y/Z acceleration in mg. `ERR,INIT` indicates initialization failure and `ERR,READ` indicates a read failure. Check the sequence numbers and device timestamps for gaps.

Use Python with pyserial installed. Replace the example COM port and output directory with your own values.

~~~powershell
$captureDir = Join-Path (Resolve-Path '..\..\..\..\..\..') 'log\gesture-left-01'
python .\tools\record_capture.py --port COM4 --seconds 10 --label swipe_left --out $captureDir
~~~

The script saves the raw log in `serial.txt`, samples with segment IDs in `samples.csv` and capture statistics in `summary.json`. To replay an existing file, use `--input <serial-log>` in place of `--port`. Use a new output directory for every recording or replay.
