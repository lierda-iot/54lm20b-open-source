#pragma once

#include "result.h"

#define AXES 3
#define WINDOW 128
#define SHIFT 20
#define CLASS_COUNT 3
#define PERIOD_MS 10
#define INFERENCE_MS (SHIFT * PERIOD_MS)

struct prediction {
    enum gesture action;
    float best;
    float second;
};

int init_model(void);
int feed_model(int16_t *xyz, struct prediction *prediction);
void reset_motion(void);
void track_motion(const int16_t *xyz, uint64_t now, bool ready);
bool confirm_action(const struct prediction *prediction, uint64_t now);
