#include "dial_face.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define CENTER (DIAL_SIZE / 2)
#define RIM 166
#define RIM_INNER 164
#define TICKS_PER_QUARTER 18
#define TICKS_PER_MAJOR 3
#define LABEL_RADIUS 116
#define DIGIT_ADVANCE 21
#define ROSE_RADIUS 56
#define ROSE_TAPER 4
#define MARK_TOP 19
#define MARK_HEIGHT 14
#define BACKGROUND 0x0021
#define RING 0x2349
#define MINOR_TICK 0x7C53
#define WHITE 0xF7DF
#define ACCENT 0x45FC
#define NORTH 0xFE84
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

struct strip {
    uint16_t *pixels;
    int y;
};

struct point {
    int x;
    int y;
};

/* 单个象限的刻度中心，按顺时针旋转复用，不需要浮点三角函数。 */
static const struct point s_marks[TICKS_PER_QUARTER] = {
    {0, -154}, {13, -153}, {27, -152}, {40, -149}, {53, -145}, {65, -140},
    {77, -133}, {88, -126}, {99, -118}, {109, -109}, {118, -99}, {126, -88},
    {133, -77}, {140, -65}, {145, -53}, {149, -40}, {152, -27}, {153, -13},
};

static void dot(const struct strip *s, int x, int y, int r, uint16_t color)
{
    for (int j = y - r; j <= y + r; ++j) {
        if (j < s->y || j >= s->y + DIAL_ROWS) {
            continue;
        }
        for (int i = x - r; i <= x + r; ++i) {
            if (0 <= i && i < DIAL_SIZE &&
                (i - x) * (i - x) + (j - y) * (j - y) <= r * r) {
                s->pixels[(j - s->y) * DIAL_SIZE + i] = color;
            }
        }
    }
}

static void stroke(const struct strip *s, int x, int y, int x1, int y1, int r, uint16_t color)
{
    if ((y + r < s->y && y1 + r < s->y) ||
        (y - r >= s->y + DIAL_ROWS && y1 - r >= s->y + DIAL_ROWS)) {
        return;
    }
    const int dx = abs(x1 - x);
    const int dy = abs(y1 - y);
    const int steps = dx > dy ? dx : dy;
    if (0 == steps) {
        dot(s, x, y, r, color);
        return;
    }
    for (int i = 0; i <= steps; ++i) {
        dot(s, x + (x1 - x) * i / steps, y + (y1 - y) * i / steps, r, color);
    }
}

static void numeral(const struct strip *s, int x, int y, const struct point *path,
                    size_t count, uint16_t color)
{
    for (size_t i = 1; i < count; ++i) {
        stroke(s, x + path[i - 1].x, y + path[i - 1].y,
               x + path[i].x, y + path[i].y, 2, color);
    }
}

/* 固定角度以屏幕上边为 0°，顺时针递增。数字始终正向可读。 */
static void angle(const struct strip *s, int x, int y, const char *text, uint16_t color)
{
    static const struct point zero[] = {
        {-7,-7},{-5,-11},{0,-12},{5,-11},{7,-7},{7,7},{5,11},{0,12},
        {-5,11},{-7,7},{-7,-7}
    };
    static const struct point one[] = {{-6,-8},{0,-12},{0,12}};
    static const struct point two[] = {
        {-7,-7},{-5,-11},{0,-12},{5,-11},{7,-7},{7,-4},{-7,12},{7,12}
    };
    static const struct point seven[] = {{-7,-12},{7,-12},{-4,12}};
    static const struct point eight[] = {
        {0,0},{-6,-3},{-6,-8},{-4,-11},{0,-12},{4,-11},{6,-8},{6,-3},
        {0,0},{-6,3},{-7,8},{-4,11},{0,12},{4,11},{7,8},{6,3},{0,0}
    };
    static const struct point nine[] = {
        {-5,12},{1,11},{6,5},{7,-5},{5,-10},{0,-12},{-5,-10},{-7,-6},
        {-6,-1},{-2,2},{3,2},{7,-1}
    };
    if (NULL == text || NULL == s) {
        return;
    }
    const int digits = (int)strlen(text);
    x -= (digits - 1) * DIGIT_ADVANCE / 2 + 6;
    for (int i = 0; i < digits; ++i) {
        switch (text[i]) {
        case '0': numeral(s, x, y, zero, COUNT(zero), color); break;
        case '1': numeral(s, x, y, one, COUNT(one), color); break;
        case '2': numeral(s, x, y, two, COUNT(two), color); break;
        case '7': numeral(s, x, y, seven, COUNT(seven), color); break;
        case '8': numeral(s, x, y, eight, COUNT(eight), color); break;
        case '9': numeral(s, x, y, nine, COUNT(nine), color); break;
        default: return;
        }
        x += DIGIT_ADVANCE;
    }
    dot(s, x - 5, y - 10, 5, color);
    dot(s, x - 5, y - 10, 2, BACKGROUND);
}

void draw_dial_strip(uint16_t *pixels, int first_y)
{
    if (NULL == pixels || 0 > first_y || DIAL_SIZE - DIAL_ROWS < first_y) {
        return;
    }
    /* 先绘制纵向对称的图带，再将图带内像素逆序，整幅旋转 180°。 */
    first_y = DIAL_SIZE - DIAL_ROWS - first_y;
    const struct strip s = {pixels, first_y};
    for (int y = first_y; y < first_y + DIAL_ROWS; ++y) {
        const int dy = y - CENTER;
        for (int x = 0; x < DIAL_SIZE; ++x) {
            const int dx = x - CENTER;
            const int rr = dx * dx + dy * dy;
            const int tip = y - MARK_TOP;
            uint16_t color = (rr >= RIM_INNER * RIM_INNER && rr <= RIM * RIM) ? RING : BACKGROUND;
            if (0 <= tip && tip < MARK_HEIGHT && abs(dx) <= tip) {
                color = NORTH;
            }
            pixels[(y - first_y) * DIAL_SIZE + x] = color;
        }
    }
    for (int i = 0; i < TICKS_PER_QUARTER; ++i) {
        int x = s_marks[i].x;
        int y = s_marks[i].y;
        for (int q = 0; q < 4; ++q) {
            if (0 != i || 0 != q) {
                if (0 == i) {
                    dot(&s, CENTER + x, CENTER + y, 4, WHITE);
                } else if (0 == i % TICKS_PER_MAJOR) {
                    stroke(&s, CENTER + x, CENTER + y, CENTER + x * 94 / 100,
                           CENTER + y * 94 / 100, 3, WHITE);
                } else {
                    dot(&s, CENTER + x, CENTER + y, 2, MINOR_TICK);
                }
            }
            const int previous_x = x;
            x = -y;
            y = previous_x;
        }
    }
    angle(&s, CENTER, CENTER - LABEL_RADIUS, "0", NORTH);
    angle(&s, CENTER + LABEL_RADIUS - 4, CENTER, "90", WHITE);
    angle(&s, CENTER, CENTER + LABEL_RADIUS, "180", WHITE);
    angle(&s, CENTER - LABEL_RADIUS + 11, CENTER, "270", WHITE);
    /* 四向基准图案仅标识屏幕坐标，不指示实时航向。 */
    for (int y = first_y; y < first_y + DIAL_ROWS; ++y) {
        for (int x = CENTER - ROSE_RADIUS; x <= CENTER + ROSE_RADIUS; ++x) {
            const int dx = abs(x - CENTER);
            const int dy = abs(y - CENTER);
            if (dy + ROSE_TAPER * dx <= ROSE_RADIUS || dx + ROSE_TAPER * dy <= ROSE_RADIUS) {
                pixels[(y - first_y) * DIAL_SIZE + x] =
                    (y < CENTER && dy > dx) ? NORTH : ACCENT;
            }
        }
    }
    dot(&s, CENTER, CENTER, 10, BACKGROUND);
    dot(&s, CENTER, CENTER, 5, WHITE);

    const int count = DIAL_SIZE * DIAL_ROWS;
    for (int i = 0; i < count / 2; ++i) {
        const int j = count - 1 - i;
        const uint16_t tmp = pixels[i];
        pixels[i] = pixels[j];
        pixels[j] = tmp;
    }
}
