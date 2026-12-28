# BADGE three-axis gesture recognition firmware

[中文](README.md) · **English**

The M20B reads three-axis acceleration from the DA228EC at 100 Hz and passes X, Y and Z to Neuton 98030 v20 as signed integers in mg. Each window contains 128 samples and advances by 20 samples. The device uses motion amplitude, class confidence and results from consecutive windows to detect left swipes, right swipes and double shakes. It sends at most one notification per movement.

## SDK versions

Use **nRF Connect SDK v3.4.1** with **Nordic Edge AI Add-on v3.0.0**. The add-on's [west.yml](https://github.com/nrfconnect/sdk-edge-ai/blob/v3.0.0/west.yml) pins `nrf` to `v3.4.1`. Before changing SDK versions, check the matching add-on and model runtime against [Nordic's version compatibility rules](https://nrfconnectdocs.nordicsemi.com/addons/addon-edge-ai/latest/releases_and_maturity/release_model.html).

## Build and flash

Open this directory in Windows PowerShell. The scripts default to `C:\ncs\v3.4.1`, `C:\ncs\toolchains\4f5b6ad6dd` and `C:\ncs\sdk-edge-ai-3.0.0`. Use `-NcsBase` and `-ToolchainBase` to override the SDK and toolchain paths. For the build, `-EdgeAI` selects the add-on root containing `zephyr/module.yml`. The board target is `nrf54lm20dk/nrf54lm20b/cpuapp`.

Replace the placeholder with your J-Link serial number. **The flash script erases the entire chip, programs the image, verifies it and resets the board.**

```powershell
.\build.ps1
.\flash.ps1 -SerialNumber '<J-Link serial number>'
```

The build output is in `gccout/badge_gesture_application` under the source repository root. The [training firmware](../training/README_EN.md) and recognition firmware use separate build directories.

## Operation

Hold the board in the same physical orientation you used during data collection. The [dial](../README_EN.md#dial-orientation-and-bluetooth) is a visual guide. Rotating the image leaves the X, Y and Z axes unchanged. Advertising and connection transmit power are set to +8 dBm. The device requests a connection interval of 15–30 ms, zero peripheral latency and an 8-second supervision timeout. The two peers negotiate the actual values. After a disconnect, the device resumes advertising. Once the display app reconnects and subscribes, it receives the current status before displaying new gestures.

Power on the board, connect the [display app](../display_host/README_EN.md) to `BADGE-APP-XXXX` and wait for the device to become ready. Inference runs on the board and works offline. BLE carries only [device status and gesture events (protocol in Chinese)](../docs/application-ble-protocol.md). After USB CDC enumeration, assert DTR in a serial terminal to read `GESTURE`, `ERR` and inference diagnostics. Use the training firmware for individual XYZ samples. The recognition firmware does not stream them. The BLE display works without USB.

Model v20 has three gesture classes. Motion thresholds and confidence checks filter invalid windows, but other movements can still trigger detections. Consecutive movements without a pause may merge into one event. Subtle movements may go undetected.

In handheld tests the device repeatedly classified right swipes as left swipes. See [Known issues](../README_EN.md#known-issues).
