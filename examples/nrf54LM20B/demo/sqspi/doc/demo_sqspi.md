# sQSPI 独立硬件测试

本例程从 dzbj 中拆出，独立使用 sQSPI 外设，不启动 LVGL、触摸或手表页面。
源码为 `src/user_main.c`、`src/sqspi_test.c`，头文件与对应源码一起位于 `src/`。

在例程根目录 `examples/nrf54LM20B/demo/sqspi/` 运行：

```bash
./build.sh
./download.sh
```

或在仓库根运行 `make sqspi`。默认产物为 `gccout/demo_sqspi/v3.4.0/build/zephyr/zephyr.hex`。

在 `prj.conf` 中设置 `CONFIG_APP_SQSPI_TEST_FREQ`，默认 8000000 Hz，便于逻辑分析仪采样。
程序检查 sQSPI 设备、单线和四线传输及显示 ID 读取，详细结果见串口日志，完成后停留在等待循环。
本例程直接调用 Zephyr MSPI，不执行 GC9B72 初始化或 LCD 驱动中的 64MHz 硬件补偿；测试 LCD 64MHz 请使用同级 `lcd` 例程。

接线见 `boards/` 的 DK overlay。烧录本程序会替换手表固件，恢复手表时重新烧录 dzbj 的产物。

## 文件结构

```text
sqspi/
├── src/
│   ├── user_main.c/.h  # 用户入口
│   └── sqspi_test.c/.h # sQSPI 事务测试
├── doc/demo_sqspi.md
├── boards/
├── CMakeLists.txt、Kconfig、prj.conf
└── build.sh、download.sh
```

所有例程源码和头文件集中在 src，不再单独设置 inc；构建和烧录脚本用法及输出路径保持不变。
