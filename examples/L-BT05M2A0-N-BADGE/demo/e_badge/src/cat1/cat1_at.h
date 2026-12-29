#pragma once
#include "cat1.h"
#include <stdbool.h>
#include <stdint.h>

enum cat1_cmd { PROBE, ECHO_OFF, SIM_QUERY, REG_QUERY, SIGNAL_QUERY, SHUTDOWN };
struct cat1_at {
    enum cat1_cmd cmd;
    enum cat1_signal signal;
    int value, registration, csq;
    int64_t due, deadline;
    unsigned failures;
    bool waiting, online, done, confirmed;
};

/* Single owner, monotonic milliseconds. Only emit a command when it is due. */
const char *cat1_at_next(struct cat1_at *at, int64_t now, bool stop);
void cat1_at_line(struct cat1_at *at, int64_t now, const char *line);
