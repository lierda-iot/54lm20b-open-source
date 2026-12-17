#pragma once

#include <stdint.h>
#include <stdbool.h>

enum device_status { READY, INIT_ERROR, READ_ERROR, MODEL_ERROR, PREPARING };
enum gesture { NONE = 0, LEFT = 2, RIGHT, DOUBLE_SHAKE };
enum packet_type { EVENT = 1, STATUS };

struct result {
    uint64_t ms;
    uint32_t seq;
    uint8_t type;
    uint8_t code;
    uint8_t confidence;
};

void send_ble(const struct result *record);
void send_usb(const struct result *record);
void write_debug(const char *format, ...);
