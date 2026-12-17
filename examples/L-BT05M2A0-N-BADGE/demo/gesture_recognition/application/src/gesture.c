#include "gesture.h"
#include <zephyr/sys/util.h>

#define TRIGGER_MG 300
#define REST_MG 120
#define REST_SAMPLES 20
#define MIN_MOTION_MS 400
#define TAIL_MS 400
#define EXPIRE_MS 2000
#define STRONG_SCORE 0.95f
#define STRONG_MARGIN 0.50f
#define MIN_SCORE 0.80f
#define MIN_MARGIN 0.30f

/* 逐点检测运动边界，不改变模型的分窗和原始输入。 */
static struct motion {
    int16_t data[SHIFT][AXES];
    uint8_t pos;
    uint8_t quiet;
    bool moving;
    bool eligible;
    uint64_t start;
    uint64_t end;
    enum gesture candidate;
} s_motion;

void reset_motion(void)
{
    s_motion = (struct motion){0};
}

void track_motion(const int16_t *xyz, uint64_t now, bool ready)
{
    if (NULL == xyz) {
        return;
    }
    int32_t span = 0;
    for (int axis = 0; axis < AXES; ++axis) {
        s_motion.data[s_motion.pos][axis] = xyz[axis];
        int32_t low = xyz[axis], high = low;
        for (int i = 0; i < SHIFT; ++i) {
            const int32_t v = s_motion.data[i][axis];
            low = MIN(v, low);
            high = MAX(v, high);
        }
        span = MAX(span, high - low);
    }
    s_motion.pos = (s_motion.pos + 1) % SHIFT;
    if (!ready) {
        return;
    }
    if (!s_motion.moving && span >= TRIGGER_MG) {
        s_motion.moving = true;
        s_motion.eligible = true;
        s_motion.candidate = NONE;
        s_motion.start = now;
        s_motion.quiet = 0;
        write_debug("START,%llu,%d", (unsigned long long)now, (int)span);
    }
    if (s_motion.moving) {
        s_motion.quiet = span <= REST_MG ? s_motion.quiet + 1 : 0;
        if (s_motion.quiet >= REST_SAMPLES) {
            s_motion.moving = false;
            s_motion.end = now;
            write_debug("END,%llu", (unsigned long long)now);
        }
    }
    if (s_motion.eligible && ((now - s_motion.start > EXPIRE_MS) ||
        (!s_motion.moving && now - s_motion.end > TAIL_MS))) {
        s_motion.eligible = false;
        write_debug("REJECT,TIMEOUT");
    }
}

bool confirm_action(const struct prediction *p, uint64_t now)
{
    if (NULL == p || !s_motion.eligible || now - s_motion.start < MIN_MOTION_MS) {
        return false;
    }
    const float margin = p->best - p->second;
    if (p->best < MIN_SCORE || margin < MIN_MARGIN) {
        s_motion.candidate = NONE;
        write_debug("REJECT,SCORE");
        return false;
    }
    if (s_motion.candidate == p->action ||
        (p->best >= STRONG_SCORE && margin >= STRONG_MARGIN)) {
        s_motion.eligible = false;
        return true;
    }
    s_motion.candidate = p->action;
    return false;
}
