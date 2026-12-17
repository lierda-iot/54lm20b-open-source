#include "gesture_adv.h"

#include <errno.h>
#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(gesture_adv, LOG_LEVEL_INF);

#define RETRY_MS 500
#define WARN_INTERVAL 20
BUILD_ASSERT(CONFIG_BT_MAX_CONN == 1, "广播管理仅支持单连接");
BUILD_ASSERT(CONFIG_BT_CTLR_TX_PWR_DBM == 8, "请检查 BADGE 发射功率配置");

enum adv_state { ADV_DISABLED, ADV_ALLOWED, ADV_CONNECTED };
static atomic_t s_state = ATOMIC_INIT(ADV_DISABLED);
static const char *s_name;
static const uint8_t *s_service;
static void advertise(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(s_work, advertise);

static void advertise(struct k_work *work)
{
    ARG_UNUSED(work);
    static unsigned int s_failures;

    if (ADV_ALLOWED != atomic_get(&s_state)) {
        return;
    }
    const struct bt_data ad[] = {
        BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
        BT_DATA(BT_DATA_UUID128_ALL, s_service, GESTURE_SERVICE_BYTES),
    };
    const struct bt_data response[] = {
        BT_DATA(BT_DATA_NAME_COMPLETE, s_name, strlen(s_name)),
    };
    const int rc = bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, ad, ARRAY_SIZE(ad),
                                   response, ARRAY_SIZE(response));
    if (0 == rc || -EALREADY == rc) {
        s_failures = 0;
        if (0 == rc) {
            LOG_INF("广播已开启 %s，配置功率 %d dBm", s_name, CONFIG_BT_CTLR_TX_PWR_DBM);
        }
        return;
    }
    if (ADV_ALLOWED == atomic_get(&s_state)) {
        if (0 == (s_failures++ % WARN_INTERVAL)) {
            LOG_WRN("广播启动失败 %d，%d ms 后重试", rc, RETRY_MS);
        }
        /* 不推迟连接资源已回收时提交的立即重试。 */
        (void)k_work_schedule(&s_work, K_MSEC(RETRY_MS));
    }
}

void gesture_adv_start(const char *name, const uint8_t service[GESTURE_SERVICE_BYTES])
{
    if (NULL == name || '\0' == name[0] || NULL == service) {
        LOG_ERR("广播名称或服务为空");
        return;
    }
    s_name = name;
    s_service = service;
    atomic_set(&s_state, ADV_ALLOWED);
    gesture_adv_recycled();
}

void gesture_adv_connected(void)
{
    atomic_set(&s_state, ADV_CONNECTED);
    (void)k_work_cancel_delayable(&s_work);
}

void gesture_adv_disconnected(void)
{
    /* 断开后可能还持有最后一个连接引用，先设置兜底重试。 */
    if (ADV_DISABLED != atomic_get(&s_state)) {
        atomic_set(&s_state, ADV_ALLOWED);
        (void)k_work_schedule(&s_work, K_MSEC(RETRY_MS));
    }
}

void gesture_adv_recycled(void)
{
    if (ADV_ALLOWED == atomic_get(&s_state)) {
        (void)k_work_reschedule(&s_work, K_NO_WAIT);
    }
}
