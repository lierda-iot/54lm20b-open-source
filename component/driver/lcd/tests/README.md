# LCD 电脑端验证

在仓库根执行 `python3 component/driver/lcd/tests/run_host_test.py`。

测试真实公共 API、GC9B72 像素协议以及使用硬件替身的 Zephyr 后端，包含 32/64MHz 选择、错误处理和设备表分发。传输测试使用 dzbj 的 `src/lcd_board.c`、`src/lcd_board.h` 作为设备配置样例；不参与固件构建，不测量真实硬件 FPS。
