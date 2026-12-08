/**
 * @file liot_lcdDev.h
 * @brief LCD 器件驱动侧的数据包与硬件传输接口。
 */
#ifndef LIOT_LCD_DEV_H
#define LIOT_LCD_DEV_H
#include "liot_lcd.h"

/**
 * @defgroup liot_lcd_dev LCD 器件驱动接口
 * @brief 为 LCD 芯片驱动提供同步数据包传输和延时服务。
 * @details 器件回调由公共 LCD 服务调用，外层已持有公共 API 锁及一次
 *          runtime-PM 引用。平台适配负责传输通道和时钟选择。
 * @note 本组接口用于线程上下文中的器件回调，不再次获取外层锁。
 *       器件回调不得递归调用会获取该锁的公共 LCD API。
 * @{
 */

/**
 * @brief LCD 器件驱动使用的不透明服务句柄。
 * @details 与 liot_lcd_handle_t 为同一类型，驱动不直接访问服务私有成员。
 */
typedef liot_lcd_handle_t liot_hal_lcd_handle_t;

/**
 * @brief 一次 LCD 同步发送事务的数据包描述。
 * @details 命令、地址和载荷在同一次片选有效期间发送；字段描述传输内容，
 *          实际通道模式和频率由平台结合设备配置选择。
 * @note 当前 Zephyr port 要求命令和地址阶段长度均为 1 至 4 字节；
 *       单线载荷最多 32 字节，四线载荷缓冲区必须按 4 字节对齐。
 */
typedef struct
{
    uint8_t instruction;    /**< 指令值，当前字段宽度为 8 位。 */
    uint32_t address;       /**< 地址阶段发送的地址值。 */
    uint8_t command_length, /**< 命令阶段长度，单位为字节。 */
        address_length;     /**< 地址阶段长度，单位为字节。 */
    bool quad;              /**< true 使用四线载荷模式；false 使用单线模式。 */
    const void *data;       /**< 载荷缓冲区；length 大于 0 时不能为空。 */
    size_t length;          /**< 载荷长度，单位为字节，可为 0。 */
} liot_lcd_packet_t;

/**
 * @brief 同步发送一个完整的 LCD 数据包。
 * @param[in] handle 有效且处于活动状态的 LCD 服务句柄。
 * @param[in] packet 数据包描述，不能为空；其载荷在函数返回前必须保持有效。
 * @retval 0 数据包传输成功返回。
 * @retval -EBADF handle 无效、实例不处于活动状态，或 packet 为空。
 * @retval -EINVAL 载荷指针与长度不匹配、阶段长度不在支持范围，或四线
 *                 载荷缓冲区未按 4 字节对齐。
 * @retval -EMSGSIZE 单线载荷长度超过当前平台的 32 字节上限。
 * @return 其他负值为平台模式配置或底层 MSPI 传输返回的错误码。
 * @pre 外层服务已获取公共 API 锁和 runtime-PM 引用，且在线程上下文调用。
 * @note 函数返回后调用方可复用数据包和载荷缓冲区；传输成功不表示已经
 *       读取或验证面板的实际显示结果。
 */
int liot_hal_lcd_transmit(liot_hal_lcd_handle_t handle, const liot_lcd_packet_t *packet);

/**
 * @brief 在当前线程中执行 LCD 初始化或状态稳定所需的延时。
 * @param[in] milliseconds 延时时间，单位为毫秒。
 * @pre 只能在线程上下文调用，不用于中断或忙等时序。
 * @note 延时由平台实现，实际恢复执行时间受系统调度影响。
 */
void liot_hal_lcd_delay_ms(uint32_t milliseconds);

/** @} */

#endif
