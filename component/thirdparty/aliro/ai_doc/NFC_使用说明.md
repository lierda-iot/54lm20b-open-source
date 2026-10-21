# NCS Door Lock NFC 使用说明

从代码编译到验证 NFC 硬件正常检测的完整操作步骤。

---

## 一、编译

### 1.1 路径要求
- 项目放在盘符根目录附近，避免 Windows 路径过长问题
- 示例路径：`D:\Aliro_demo\ncs-door-lock-and-access-control`

### 1.2 编译命令

必须使用 `-d` 参数指定外部构建目录，否则构建目录嵌套在 `ZEPHYR_EXTRA_MODULES` 路径内会导致头文件引用失败。

```powershell
cd D:\Aliro_demo\ncs-door-lock-and-access-control

west build -b nrf54l15dk/nrf54l15/cpuapp applications/aliro-access-control-app -d D:/build/aliro "-DZEPHYR_EXTRA_MODULES=D:/Aliro_demo/ncs-door-lock-and-access-control" --pristine
```

### 1.3 烧录

```powershell
west flash -d D:/build/aliro
```

烧录时也必须带 `-d` 参数，指向编译使用的构建目录。

---

## 二、硬件连接

### 2.1 硬件清单
- 主板：nRF54L15DK
- NFC 扩展板：X-NUCLEO-NFC12A1（ST25R3916 芯片）

### 2.2 引脚连接

| 功能 | 引脚 |
|------|------|
| SPI SCK | P1.13 |
| SPI MOSI | P1.11 |
| SPI MISO | P1.12 |
| SPI CS | P2.8 |
| 中断 | P0.4 |
| 电源控制 | P2.6 |

### 2.3 串口

nRF54L15DK 通过 USB 枚举两个虚拟串口，Shell 命令和 Log 输出共用第一个 COM 口（编号较小的），波特率 115200。

---

## 三、启动 NFC 轮询

烧录上电后，NFC 轮询默认**不会启动**。代码中 `AliroStart()` 仅在 Reader 私钥和标识符都已配置后才会执行。

### 3.1 连接串口终端

使用 PuTTY、Tera Term 或 VS Code Serial Monitor 连接第一个 COM 口，波特率 115200。

### 3.2 配置 Reader 信息

输入以下 shell 命令（测试用随机值即可）：

```shell
reader private_key set 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef

reader identifier 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
```

参数说明：
- `private_key`：32 字节 = 64 个十六进制字符
- `identifier`：32 字节 = 64 个十六进制字符

### 3.3 确认 NFC 已启动

配置 identifier 后，日志立刻输出以下内容说明 NFC 轮询已启动：

```
[nfc_st_rfal_impl] RfalNfcInit: RFAL: Discovery configured (devLimit=1, duration=50ms, maxBR=3, compMode=1)
```

---

## 四、验证 NFC 检测

### 4.1 测试方法

将手机（开启 NFC）或任意 NFC 卡片靠近 X-NUCLEO-NFC12A1 板子的天线区域。

### 4.2 预期日志

检测到 NFC 设备时，日志输出：

```
[nfc_st_rfal_impl] RFAL: Active device type = 0
[nfc_st_rfal_impl] SelectTag: RFAL: NFCA Passive ISO-DEP device found. UID:
                              08 4c c5 37
[NFC transport ready for handle 0x...]
[Creating NFC session]
```

看到 `NFCA Passive ISO-DEP device found` 和 UID 信息，说明 NFC 硬件工作正常。

### 4.3 查看芯片信息

```shell
dl info
```

输出示例：
```
Aliro version: v1.1.0-rc1-47-g0c1d4a70
NFC reader: ST25R300
```

能正确显示 NFC reader 芯片型号，说明 SPI 通信正常。

---

## 五、常用命令速查

```shell
# Reader 配置
reader private_key set <64hex>      # 设置私钥
reader identifier <64hex>           # 设置标识符
reader private_key list             # 查看公钥

# 系统信息
dl info                             # 查看版本和芯片信息

# Access Credential（开锁需要）
dl provisioning AC_key list         # 查看公钥列表
dl provisioning AC_key set 0 <130hex>  # 设置公钥
dl provisioning AC_key clear all    # 清除所有公钥

# 恢复出厂
dl factory_reset
```

---

## 六、故障排查

| 问题 | 原因 | 解决方法 |
|------|------|----------|
| 编译报头文件找不到 | 构建目录在 ZEPHYR_EXTRA_MODULES 路径内 | 加 `-d D:/build/aliro` 指定外部构建目录 |
| 编译报 CMakeCache 路径冲突 | 旧 build 目录残留 | 删除旧 build 目录 + `--pristine` |
| 烧录报找不到 build.ninja | 未指定构建目录 | `west flash -d D:/build/aliro` |
| 手机靠近无反应 | 未配置 Reader 私钥和标识符 | 执行第三章配置步骤 |
| dl info 显示不了芯片信息 | SPI 连接异常 | 检查硬件接线 |
