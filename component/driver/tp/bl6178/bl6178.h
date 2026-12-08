/**
 * @file bl6178.h
 * @brief BL6178 单点触摸输入与逻辑状态查询接口。
 */
#ifndef BL6178_H
#define BL6178_H
#include <stdbool.h>
#include <stdint.h>

/**
 * @defgroup bl6178 BL6178 触摸驱动
 * @brief 提供触摸初始化、单消费者输入读取及故障取消计数。
 * @details I2C 读取在工作队列中进行；UI 线程消费逻辑输入并取得最近状态。
 *          驱动按固定面板范围校验坐标，不进行轴交换、缩放或校准。
 * @{
 */

/** @brief BL6178 的 7 位 I2C 从机地址，不需要再左移。 */
#define BL6178_I2C_ADDR 0x2C

/** @brief 触摸面板宽度，单位为像素；有效 X 范围为 0 至 359。 */
#define BL6178_PANEL_WIDTH 360

/** @brief 触摸面板高度，单位为像素；有效 Y 范围为 0 至 359。 */
#define BL6178_PANEL_HEIGHT 360

/**
 * @brief 触摸坐标，单位为像素。
 * @note 范围由触摸面板定义，与所选 LCD 驱动相互独立。
 */
struct bl6178_point
{
    int16_t x, /**< 横坐标，有效按压时位于面板宽度范围内。 */
        y;     /**< 纵坐标，有效按压时位于面板高度范围内。 */
};

/**
 * @brief 提供给 UI 的单次逻辑输入样本。
 * @note 松手时保留最后坐标；尚无有效坐标时初始为零，不能将松手坐标
 *       当作新的有效触点。
 */
struct bl6178_sample
{
    struct bl6178_point point; /**< 最近一次逻辑触点的坐标。 */
    bool pressed;              /**< true 为逻辑按下；false 为逻辑松手。 */
};

/**
 * @brief UI 最近消费的触摸状态和状态跳变累计计数。
 * @note 状态由 bl6178_read_input() 更新；计数反映 UI 观察到的状态变化，
 *       不等于硬件原始帧数或中断次数，故障产生的松手也可能被计入。
 */
struct bl6178_input_status
{
    struct bl6178_point point; /**< 最近消费的逻辑触点坐标。 */
    bool pressed;              /**< 最近消费的逻辑按压状态。 */
    uint32_t presses,          /**< 逻辑状态从松手变为按下的累计次数。 */
        releases;              /**< 逻辑状态从按下变为松手的累计次数。 */
};

/**
 * @brief 初始化触摸复位、I2C 探测、中断和工作队列处理。
 * @details 完成硬件复位并等待就绪，尝试读取芯片信息，设置输入中断并
 *          安排首次异步读取。启用 APP_TOUCH_POLL_TEST 时还会安排周期轮询。
 * @retval 0 初始化流程成功返回，输入读取由工作队列异步处理。
 * @retval -ENODEV I2C 或 GPIO 控制器尚未就绪。
 * @return 其他负值为复位 GPIO、I2C 探测或中断配置返回的错误码。
 * @pre 在线程上下文调用，板级已提供有效的触摸供电、I2C 和 RST/INT 配置。
 * @note 当前实现没有重复初始化的幂等性保证，应由应用在上电初始化流程
 *       中调用一次。芯片 ID 不匹配当前仅告警；返回 0 不单独证明芯片身份、
 *       固件匹配或触摸精度已通过验证。
 */
int bl6178_init(void);

/**
 * @brief 原子读取运行态触摸故障取消事件的累计次数。
 * @return 无效帧或最终未恢复的读取错误引发的取消事件数，初始为 0。
 * @note 故障取消可能产生逻辑松手，但不表示用户完成了一次物理点击。
 *       位置验收应比较本计数的变化，避免把故障松手当作正常松手通过测试。
 */
uint32_t bl6178_get_fault_count(void);

/**
 * @brief 从输入队列非阻塞取得单次逻辑触摸状态。
 * @param[out] sample 用于保存输入样本的结构体，不能为空。
 * @details 无新输入时保留最近状态。收到松手事件且队列中仍有最后按压点时，
 *          先返回该按压点，下一次调用再返回松手，以保留短按的逻辑顺序。
 * @pre 驱动已初始化；由同一 UI 线程作为唯一消费者调用，sample 指针有效。
 * @note 本接口不直接发起 I2C 读取。调用会更新最近状态及逻辑按下/松手计数，
 *       故障产生的松手需结合 bl6178_get_fault_count() 区分。
 */
void bl6178_read_input(struct bl6178_sample *sample);

/**
 * @brief 复制最近一次 UI 输入状态及累计计数。
 * @param[out] status 用于保存状态快照的结构体，不能为空。
 * @pre 与 bl6178_read_input() 在同一 UI 线程调用，status 指针有效。
 * @note 本接口不消费输入队列，也不刷新触摸硬件状态；应由输入消费者持续
 *       调用 bl6178_read_input() 更新状态后再查询。
 */
void bl6178_get_input_status(struct bl6178_input_status *status);

/** @} */

#endif
