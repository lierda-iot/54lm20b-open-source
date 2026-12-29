# Three-axis gesture recognition on BADGE

[中文](README.md) · **English**

This demo runs on the L-BT05M2A0-N-BADGE V01. The training firmware reads three-axis acceleration from the onboard DA228EC. On Windows, you label the recordings and export them for Nordic Edge AI Lab. The application firmware runs the trained model on the M20B.

| Directory | Purpose |
| --- | --- |
| [Training firmware](training/README_EN.md) | Build and flash separately to stream three-axis samples over BLE or USB serial. |
| [Training app for Windows](training_host/README_EN.md) | Record, label and export CSV files using the [training protocol (Chinese)](docs/training-ble-protocol.md). |
| [Recognition firmware](application/README_EN.md) | Run inference on the M20B, send confirmed events over BLE and output diagnostics over USB. |
| [Display app for Windows](display_host/README_EN.md) | Connect automatically and display gestures as they arrive using the [application protocol (Chinese)](docs/application-ble-protocol.md). |

## SDK versions

| Firmware | nRF Connect SDK (NCS) | Edge AI Add-on |
| --- | --- | --- |
| [Training](training/README_EN.md) | v3.4.0 (verified) | Not required |
| [Recognition](application/README_EN.md) | v3.4.1 | v3.0.0 |

Build each image separately. Flashing either one replaces the firmware on the board. Neither Windows app requires NCS.

## Dial orientation and Bluetooth

The dial marks how to hold the board. It does not measure orientation. Both firmware projects now use the same drawing code. The dial shipped with the v20 application is rotated 180° relative to the previous training firmware. The sensor axes have not changed. If the yellow 0° mark pointed up during data collection with the older firmware, keep the board in the same physical orientation when running the newer application. The yellow 0° mark will point down.

Both images configure transmit power at +8 dBm for advertising and connections. After a disconnect, the board resumes connectable advertising. If advertising cannot start immediately, it retries every 500 ms. After reconnecting, start a new recording session in the training app. During a test, the display app automatically searches for the same device.

## Workflow

1. **Record and label samples.** Flash the training firmware, connect the training app to `BADGE-GESTURE-XXXX`, label left swipes, right swipes and double shakes, then export the CSV files.
2. **Train and deploy the model.** Manually upload the CSV to Nordic Edge AI Lab for training. Integrate the exported model into the application firmware. Check the inputs, window settings and class order before building and flashing. To try the demo directly, use the application with model 98030 v20 already integrated and skip collection and training.
3. **Test with the board in hand.** Run the display app, click **Start test** (开始测试) and connect to `BADGE-APP-XXXX`. When **Ready** (已就绪) appears, perform a series of gestures and check the results reported by the board.

## Known issues

- **The device often classifies right swipes as left swipes.** This happened repeatedly in handheld tests with v20. The display app shows the decision made on the device. Use the same grip as during data collection and pause briefly after each gesture. The cause is still unknown.
- The full workflow from collection and training through deployment and display has been exercised. The model recognizes only three gesture classes. Other movements can still trigger detections. Accuracy and false positive rates have yet to be measured on an independent test set.
