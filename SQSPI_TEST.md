# sQSPI 测试程序

当前 `prj.conf` 默认打开 `CONFIG_APP_SQSPI_TEST=y`，上电后不会启动 LVGL，而是运行一次 sQSPI 检查。

测试顺序如下：

1. 检查 `sqspi` 设备和 FLPR 是否 ready。
2. 使能 LCD 电源并复位 LCD（复位操作放在 sQSPI ready 之后）。
3. 以单线模式发送无数据命令和 GC9B72 `0x3A=0x55` 寄存器写入。
4. 发送 `0x04` 读取 3 字节 Display ID，并打印结果。
5. 切到 `1-1-4` Quad 模式，发送 `0x32 + 24 位地址 + 32 字节数据`，验证对齐缓冲区和四线数据。
6. 恢复单线模式并打印 PASS。

构建和烧录：

```sh
./build.sh
west flash
```

串口中应看到 `sQSPI smoke test PASS`。如果 Display ID 读取事务失败，会看到 `sQSPI TX/Quad smoke test PASS; RX ID read needs review`；如果 Display ID 是全 `00` 或全 `FF`，说明控制器传输完成但 LCD 返回线可能没有有效响应，应检查 LCD 供电、CS、SCK 和 DQ0/DQ1/DQ2/DQ3。

默认频率为 64 MHz。用逻辑分析仪观察时，可以临时改成：

```conf
CONFIG_APP_SQSPI_TEST_FREQ=8000000
```

测试成功只代表 FLPR/sQSPI API 完成了传输；要确认波形和四条数据线，还需要配合逻辑分析仪检查。

测试结束后保持在循环中，不会自动进入 LVGL。恢复原来的显示程序时，将 `CONFIG_APP_SQSPI_TEST` 改为 `n` 即可。
