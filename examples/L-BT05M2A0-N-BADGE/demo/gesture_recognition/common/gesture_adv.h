#pragma once

#include <stdint.h>

#define GESTURE_SERVICE_BYTES 16

/* 两个参数都引用固件内常驻数据，在蓝牙和名称初始化完成后调用一次。 */
void gesture_adv_start(const char *name, const uint8_t service[GESTURE_SERVICE_BYTES]);
void gesture_adv_connected(void);
void gesture_adv_disconnected(void);
void gesture_adv_recycled(void);
