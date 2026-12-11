#include "cst820_protocol.h"
#include <errno.h>

int cst820_decode(const uint8_t *frame, size_t length, struct cst820_sample *sample)
{
    if (!frame || !sample || length < 7)
    {
        return -EINVAL;
    }
    unsigned points = frame[2] & 0x0f;
    if (points > 1)
    {
        return -EBADMSG;
    }
    sample->pressed = points == 1;
    if (!sample->pressed)
    {
        /* Released reports can leave coordinate bytes undefined. */
        return 0;
    }
    int x = ((frame[3] & 0x0f) << 8) | frame[4];
    int y = ((frame[5] & 0x0f) << 8) | frame[6];
    if (x >= CST820_PANEL_WIDTH || y >= CST820_PANEL_HEIGHT)
    {
        return -ERANGE;
    }
    sample->point = (struct cst820_point){x, y};
    return 0;
}
