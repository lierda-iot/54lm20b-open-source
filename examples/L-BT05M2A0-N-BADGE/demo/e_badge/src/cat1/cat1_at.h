#pragma once
#include "cat1.h"
#include <stdbool.h>
#include <stdint.h>

enum cat1_cmd {
    ESCAPE, MODEM_RESET, WAIT_RDY, BAUD_CHECK, PROBE, ECHO_OFF,
    ERROR_CODES, SLOT_READ, SLOT_ENABLE, SIM_CONFIG, SIM_DETECT, SIM_PERIOD, SIM_VERIFY,
    SIM_QUERY, REG_QUERY, SIGNAL_QUERY, SLOT_STATUS, SHUTDOWN
};
struct cat1_at {
    enum cat1_cmd cmd;
    enum cat1_signal signal;
    int value, registration, csq;
    int64_t due, deadline;
    unsigned failures;
    uint8_t rate_index;
    bool waiting, online, done, confirmed, recovered, ready;
    bool slot_attempted, slot_status, ec_config, lowercase_period;
    int8_t detect, period;
};

void cat1_at_init(struct cat1_at *at, int64_t uart_ready_ms);
uint32_t cat1_at_baud(const struct cat1_at *at);
/* Single owner, monotonic milliseconds. "+++" is sent without CRLF. */
const char *cat1_at_next(struct cat1_at *at, int64_t now, bool stop);
void cat1_at_line(struct cat1_at *at, int64_t now, const char *line);
