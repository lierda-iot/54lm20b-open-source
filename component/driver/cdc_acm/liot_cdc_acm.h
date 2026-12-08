/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file liot_cdc_acm.h
 * @brief USB CDC ACM 通用传输接口。
 */
#ifndef LIOT_CDC_ACM_H
#define LIOT_CDC_ACM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @defgroup liot_cdc_acm CDC ACM 通用传输
 * @brief 提供日志和应用数据共用的单实例 USB CDC ACM 收发服务。
 * @details 使用静态发送队列缓存数据，由工作线程向底层 FIFO 提交；接收提供
 *          非阻塞、单消费者的原始字节流，不解析应用协议或自动回显。
 * @note 公共接口用于线程上下文。初始化不等待主机连接或 DTR；就绪条件包括
 *       USB 已启动、已配置、终端打开 DTR 且链路未挂起。
 * @{
 */

/**
 * @brief CDC ACM 运行状态与累计传输统计。
 * @note 统计包含日志和其他共用本传输实例的应用数据；FIFO 接受数据不等于
 *       主机已经收到数据。
 */
typedef struct
{
    bool initialized;           /**< USB 和传输工作线程是否已成功初始化。 */
    bool connected;             /**< 查询时是否已初始化且底层链路就绪。 */
    uint32_t queued_blocks;     /**< 尚未处理完的发送块数，包含正在提交的块。 */
    uint32_t accepted_blocks;   /**< 成功进入发送队列的累计块数。 */
    uint32_t dropped_blocks;    /**< 锁竞争、队列满或提交失败导致拒收/丢弃的累计块数。 */
    uint32_t submitted_blocks;  /**< 已完整提交至底层 FIFO 的累计块数。 */
    uint32_t submitted_bytes;   /**< 底层 FIFO 累计接受的字节数，包含部分提交的字节。 */
    uint32_t transport_errors;  /**< 发送块提交失败的累计次数。 */
    uint32_t rx_received_bytes; /**< 累计写入接收缓冲区的字节数。 */
    uint32_t rx_dropped_bytes;  /**< 接收溢出或会话切换时丢弃的累计字节数。 */
    int last_error;             /**< 最近记录的初始化或发送错误码；初始为 0。 */
} liot_cdc_acm_stats_t;

/**
 * @brief 初始化 USB CDC ACM 及其传输工作线程。
 * @details 单实例传输无需注册设备对象。成功初始化后重复调用仍返回 0；
 *          初始化过程不等待 USB 枚举完成或主机打开串口。
 * @retval 0 初始化成功，或实例此前已成功初始化。
 * @retval -EBUSY 初始化正在进行，或服务锁忙。
 * @retval -EWOULDBLOCK 在中断上下文调用。
 * @return 其他负值为平台初始化或工作线程启动返回的错误码。
 */
int liot_cdc_acm_init(void);

/**
 * @brief 检查 CDC ACM 当前是否可以向底层提交数据。
 * @retval true 已初始化且底层链路就绪。
 * @retval false 尚未就绪、服务锁忙，或在中断上下文调用。
 * @note 返回值为瞬时状态；false 不单独证明 USB 已物理断开。
 */
bool liot_cdc_acm_ready(void);

/**
 * @brief 复制一个完整数据块到发送队列。
 * @details 支持在初始化之前入队，以缓存启动数据。队列满时拒绝新块，
 *          不覆盖旧数据，也不截断超长数据；入队不等待队列空位或主机接收。
 * @param[in] data 待发送数据，不能为空；至少可读取 size 字节。
 * @param[in] size 数据长度，单位为字节，范围为
 *                 1 至 CONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE。
 * @retval 0 数据已复制并入队；调用方可复用原缓冲区。
 * @retval -EINVAL data 为空或 size 为 0。
 * @retval -EMSGSIZE size 超过发送块大小上限。
 * @retval -ENOSPC 发送队列已满。
 * @retval -EBUSY 服务锁忙。
 * @retval -EWOULDBLOCK 在中断上下文调用。
 * @note 返回 0 表示已排队；实际提交由工作线程完成，结果通过
 *       liot_cdc_acm_get_stats() 查询。
 */
int liot_cdc_acm_write(const void *data, size_t size);

/**
 * @brief 非阻塞读取接收缓冲区中的原始字节流。
 * @param[out] data 接收缓冲区，不能为空；至少可写入 capacity 字节。
 * @param[in] capacity 接收缓冲区容量，单位为字节，必须大于 0。
 * @param[out] received 实际读取字节数，不能为空；指针有效时，函数会先将
 *                      其置 0，再执行后续校验和读取。
 * @retval 0 已读取数据，*received 大于 0。
 * @retval -EINVAL 参数指针为空或 capacity 为 0。
 * @retval -EAGAIN 当前没有可读数据。
 * @retval -ENOTCONN 当前未就绪，包括初始化未完成、终端未打开、链路挂起，
 *                  或当前实现中的就绪检查遇到服务锁忙。
 * @retval -EWOULDBLOCK 在中断上下文调用。
 * @return 其他负值为底层接收接口返回的错误码。
 * @note 本接口按单消费者字节流使用；分帧、校验和应答由应用实现。
 *       接收溢出或会话结束可能丢弃数据，计入统计。
 * @note 主机打开 DTR 后，应等待设备提示再发送数据；打开会话之前的数据
 *       可能被丢弃。
 */
int liot_cdc_acm_read(void *data, size_t capacity, size_t *received);

/**
 * @brief 获取当前状态和累计传输统计。
 * @param[out] stats 用于保存统计快照的结构体，不能为空。
 * @retval 0 已更新 stats。
 * @retval -EINVAL stats 为空。
 * @retval -EBUSY 服务锁忙。
 * @retval -EWOULDBLOCK 在中断上下文调用。
 * @note 获取失败时保留 stats 原有内容。初始化前也可查询已入队的数据。
 *       last_error 保存最近记录的错误，后续操作成功不会自动将其清零。
 */
int liot_cdc_acm_get_stats(liot_cdc_acm_stats_t *stats);

/**
 * @brief 在有限时间内等待发送队列快照处理完毕。
 * @details 以首次成功取得服务锁时已经入队的块为等待范围，不要求等待
 *          后续新入队的数据。失败或部分提交的块会丢弃并计入错误，不重放。
 * @param[in] timeout_ms 最大等待时间，单位为毫秒；0 表示仅检查当前状态。
 * @retval 0 快照内的块已全部处理，包括提交失败后丢弃的块。
 * @retval -EAGAIN timeout_ms 为 0，且当前无法确认快照已处理完毕。
 * @retval -ETIMEDOUT 在指定时间内未能确认快照处理完毕。
 * @retval -EWOULDBLOCK 在中断上下文调用。
 * @note 本接口不直接返回工作线程的传输错误；应结合
 *       liot_cdc_acm_get_stats() 的丢弃计数和错误计数判断结果。
 *       返回 0 不代表主机已经收到数据。
 */
int liot_cdc_acm_flush(uint32_t timeout_ms);

/** @} */

#ifdef __cplusplus
}
#endif
#endif
