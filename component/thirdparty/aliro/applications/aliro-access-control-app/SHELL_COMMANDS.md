# 串口 Shell 命令参考

系统启动后在 `uart:~$` 提示符下可使用以下命令。

---

## dl — 门锁应用命令

| 命令 | 用法 | 功能 |
|------|------|------|
| `dl info` | `dl info` | 显示 Aliro 库版本号和 NFC 读卡芯片型号 |
| `dl btaddr` | `dl btaddr` | 显示设备 BLE 地址 |
| `dl factory_reset` | `dl factory_reset` | 清除 NVS 存储并重启（恢复出厂设置） |
| `dl kpersistent list` | `dl kpersistent list` | 列出所有 Kpersistent 密钥 |
| `dl kpersistent clear` | `dl kpersistent clear <index|all>` | 清除指定或全部 Kpersistent 密钥 |

### dl provisioning — 凭证配置

| 命令 | 用法 | 功能 |
|------|------|------|
| `dl provisioning AC_key list` | 直接执行 | 列出所有 Access Credential 公钥 |
| `dl provisioning AC_key set` | `dl provisioning AC_key set <key_id> <65字节hex公钥>` | 写入 AC 公钥 |
| `dl provisioning AC_key clear` | `dl provisioning AC_key clear <key_id|all>` | 清除 AC 公钥 |
| `dl provisioning CI_key list` | 直接执行 | 列出所有 Credential Issuer 公钥 |
| `dl provisioning CI_key set` | `dl provisioning CI_key set <key_id> <65字节hex公钥>` | 写入 CI 公钥 |
| `dl provisioning CI_key clear` | `dl provisioning CI_key clear <key_id|all>` | 清除 CI 公钥 |
| `dl provisioning CI_CA_key list` | 直接执行 | 显示 CI CA 公钥 |
| `dl provisioning CI_CA_key set` | `dl provisioning CI_CA_key set <65字节hex公钥>` | 写入 CI CA 公钥 |
| `dl provisioning CI_CA_key clear` | 直接执行 | 清除 CI CA 公钥 |

---

## reader — Reader 身份与证书管理

| 命令 | 用法 | 功能 |
|------|------|------|
| `reader identifier` | 无参=查看, `reader identifier <32字节hex>` =设置 | Reader 标识符（32字节） |
| `reader group_id` | 无参=查看, `reader group_id <16字节hex>` =设置 | Reader 组标识（16字节） |
| `reader group_sub_id` | 无参=查看, `reader group_sub_id <16字节hex>` =设置 | Reader 子组标识（16字节） |
| `reader private_key list` | 直接执行 | 显示 Reader 对应公钥（私钥不导出） |
| `reader private_key set` | `reader private_key set <64字符hex私钥>` | 写入 ECC P256 私钥（32字节） |
| `reader private_key clear` | 直接执行 | 清除 Reader 私钥 |
| `reader certificate list` | 直接执行 | 显示 Reader 证书内容（hex dump） |
| `reader certificate set` | `reader certificate set <hex编码证书>` | 写入 Reader 证书 |
| `reader certificate clear` | 直接执行 | 清除 Reader 证书 |
| `reader issuer_public_key list` | 直接执行 | 显示 System Issuer CA 公钥 |
| `reader issuer_public_key set` | `reader issuer_public_key set <65字节hex, 04开头>` | 写入 Issuer CA 公钥 |
| `reader issuer_public_key clear` | 直接执行 | 清除 Issuer CA 公钥 |
| `reader group_resolving_key list` | 直接执行 | 显示 Group Resolving Key |
| `reader group_resolving_key set` | `reader group_resolving_key set <32字符hex>` | 写入 Group Resolving Key（16字节） |
| `reader group_resolving_key clear` | 直接执行 | 清除 Group Resolving Key |

---

## uwb — UWB 模块命令

| 命令 | 用法 | 功能 |
|------|------|------|
| `uwb qm35_fw_version` | 直接执行 | 打印 QM35 固件版本（MK8000 暂无对应命令） |

---

## 备注

- 所有 hex 输入不带 `0x` 前缀，直接输入十六进制字符串
- 65 字节公钥 = 130 个 hex 字符（以 `04` 开头，表示未压缩 EC 点）
- 32 字节私钥 = 64 个 hex 字符
- `reader` 系列命令对应启动日志中的 warning（private key/certificate/issuer key not set）
