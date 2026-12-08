/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file liot_codecDev.h
 * @brief Codec 器件驱动侧的配置查询与硬件访问接口。
 */
#ifndef LIOT_CODEC_DEV_H
#define LIOT_CODEC_DEV_H

#include "liot_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup liot_codec_dev Codec 器件驱动接口
 * @brief 为 Codec 芯片驱动提供配置访问、寄存器读写和延时服务。
 * @details 设备类型、操作表及 LIOT_ADD_CODEC 声明宏定义于 liot_codec.h。
 *          芯片驱动定义常量 liot_hal_codecDev_t 设备对象，板级代码通过
 *          配置的 codecDev 字段选择设备，无需修改公共头文件。
 * @note 本组接口用于服务层管理的器件回调，调用上下文应为线程。
 *       回调执行时，外层服务已持有生命周期锁；本组配置和寄存器接口
 *       不会递归获取该锁。器件回调不得再次调用会获取该锁的公共 API。
 * @note 平台负责 I2C 地址、总线串行化及控制器访问；电源引用和 MCU
 *       音频时钟由服务层管理，芯片驱动回调不得自行改变这些资源的状态。
 * @{
 */

/**
 * @brief Codec 器件驱动使用的不透明服务句柄。
 * @details 与 liot_codec_handle_t 为同一类型。驱动通过本组接口访问配置和
 *          硬件，不直接访问服务层私有结构成员。
 */
typedef liot_codec_handle_t liot_hal_codec_handle_t;

/**
 * @brief 获取服务已接受的音频配置和板级主时钟频率。
 * @details 可在器件初始化回调及后续回调中调用，不要求公共实例已完成
 *          初始化。函数复制配置，不执行器件操作，也不再次获取服务锁。
 * @param[in] handle 有效且已分配的 Codec 服务句柄。
 * @param[out] config 用于保存音频配置副本，不能为空。
 * @param[out] mclk_hz 用于保存板级 MCLK 频率，单位为 Hz，不能为空。
 * @retval 0 已更新 config 和 mclk_hz。
 * @retval -EINVAL handle 无效，或任一输出指针为空。
 * @note 调用失败时，两个输出参数的原有内容均保持不变。
 */
int liot_hal_codec_get_config(liot_hal_codec_handle_t handle,
                              liot_codec_config_t *config, uint32_t *mclk_hz);

/**
 * @brief 向 Codec 的一个 8 位寄存器写入一个 8 位值。
 * @param[in] handle 有效且已分配的 Codec 服务句柄。
 * @param[in] reg 8 位寄存器地址，具体含义由所选芯片定义。
 * @param[in] value 待写入的 8 位寄存器值。
 * @retval 0 寄存器写入成功。
 * @retval -EINVAL handle 无效。
 * @retval -ENODEV 平台传输尚未初始化或 Codec 电源未使能。
 * @return 其他负值为底层 I2C 写入返回的错误码。
 * @pre 服务层已完成平台传输初始化并使能 Codec 电源，调用方处于
 *      外层服务生命周期锁保护的器件回调中。
 * @note 本接口不会自行切换电源或音频时钟，也不会再次获取服务锁。
 */
int liot_hal_codec_write_reg(liot_hal_codec_handle_t handle,
                             uint8_t reg, uint8_t value);

/**
 * @brief 从 Codec 的一个 8 位寄存器读取一个 8 位值。
 * @param[in] handle 有效且已分配的 Codec 服务句柄。
 * @param[in] reg 8 位寄存器地址，具体含义由所选芯片定义。
 * @param[out] value 用于保存读取结果，不能为空。
 * @retval 0 已读取寄存器并更新 value。
 * @retval -EINVAL handle 无效或 value 为空。
 * @retval -ENODEV 平台传输尚未初始化或 Codec 电源未使能。
 * @return 其他负值为底层 I2C 读取返回的错误码。
 * @pre 服务层已完成平台传输初始化并使能 Codec 电源，调用方处于
 *      外层服务生命周期锁保护的器件回调中。
 * @note 读取失败时，value 指向的数据保持不变；本接口不再次获取服务锁。
 */
int liot_hal_codec_read_reg(liot_hal_codec_handle_t handle,
                            uint8_t reg, uint8_t *value);

/**
 * @brief 在当前线程中执行器件初始化或状态稳定所需的延时。
 * @param[in] milliseconds 延时时间，单位为毫秒。
 * @pre 只能在线程上下文调用，不用于中断或忙等时序。
 * @note 延时由平台实现，实际恢复执行时间受系统调度影响。
 */
void liot_hal_codec_delay_ms(uint32_t milliseconds);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* LIOT_CODEC_DEV_H */
