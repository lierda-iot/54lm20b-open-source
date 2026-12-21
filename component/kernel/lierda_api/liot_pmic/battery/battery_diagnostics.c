#include "battery_diagnostics.h"
#include <string.h>

/* Event codes 1..9 use charge_reason. */
enum { DONE_EVENT = 10, STOP_EVENT, DISABLED_EVENT };
struct row { uint8_t data[DIAG_ROW]; };

static struct row ring[DIAG_PRE], frozen[DIAG_PRE + 1 + DIAG_POST];
static uint8_t header[DIAG_HEADER];
static unsigned int head, used;
static uint32_t sequence;
static uint16_t event_id;
static bool was_enabled, was_manual;
static uint8_t last_mode = DIAG_UNKNOWN, last_fault;

_Static_assert(DIAG_PAGE_SIZE <= 512, "GATT attribute limit");
_Static_assert(DIAG_PAGES * DIAG_PER_PAGE >= DIAG_PRE + 1 + DIAG_POST, "Missing rows");

static void put16(uint8_t *out, uint16_t n)
{
    out[0] = n;
    out[1] = n >> 8;
}

static void put32(uint8_t *out, uint32_t n)
{
    put16(out, n);
    put16(out + 2, n >> 16);
}

static uint8_t mode(const struct liot_battery_sample *s, const struct charge_info *c,
                    const struct charge_policy *p)
{
    if (!s || !c->valid) return DIAG_UNKNOWN;
    if (s->charger_error || s->state == LIOT_CHARGE_FAULT) return LIOT_CHARGE_FAULT;
    if (!s->vbus_present || !(c->bus & 1)) return LIOT_CHARGE_BATTERY;
    if (s->state == LIOT_CHARGE_PAUSED || c->reason == TEMPERATURE) return LIOT_CHARGE_PAUSED;
    if (p->fault) return DIAG_LOCKED;
    if (p->manual_stop) return DIAG_MANUAL;
    if (!c->enabled) return DIAG_DISABLED;
    /* Do not label contradictory phase bits as a completed charge. */
    uint8_t phases = s->charger_status & 0x1e;
    if (phases & (phases - 1)) return DIAG_UNKNOWN;
    return s->state;
}

void diag_update(uint8_t live[DIAG_HEADER], uint32_t ms, const struct liot_battery_sample *s,
                 const struct charge_info *c, const struct charge_policy *p, int sensor_error)
{
    uint8_t state = mode(s, c, p);
    uint8_t flags = c->valid | (c->enabled << 1) | (c->ntc << 2) | (c->recharge << 3) |
                    (p->manual_stop << 4) | (!!p->fault << 5) |
                    ((sensor_error >= 0) << 6) | ((s != NULL) << 7);
    struct row row = {{0}};
    uint8_t *r = row.data;
    put32(r, sequence++);
    put32(r + 4, ms);
    put32(r + 8, s && s->current_valid ? s->current_ua : INT32_MIN);
    if (s) {
        put16(r + 12, s->voltage_mv);
        put16(r + 14, s->voltage_adc);
        put16(r + 16, s->current_adc);
        put16(r + 18, s->ntc_adc);
        r[20] = s->charger_status;
        r[21] = s->charger_error;
        r[22] = s->current_status;
        r[23] = s->vbus_status;
    }
    r[24] = flags;
    r[25] = c->reason;

    uint8_t event = 0;
    if (p->fault && p->fault != last_fault) event = p->fault;
    else if (!p->fault && state == LIOT_CHARGE_FAULT && state != last_mode) event = PROTECTION;
    else if (p->manual_stop && !was_manual && !p->fault) event = STOP_EVENT;
    else if (state == LIOT_CHARGE_COMPLETE && state != last_mode) event = DONE_EVENT;
    else if (was_enabled && state == DIAG_DISABLED) event = DISABLED_EVENT;
    else if (was_enabled && state == LIOT_CHARGE_BATTERY &&
             last_mode != LIOT_CHARGE_COMPLETE) event = NO_USB;
    was_enabled = c->valid && c->enabled;
    was_manual = p->manual_stop;
    last_mode = state;
    last_fault = p->fault;

    live[0] = 1;
    live[1] = state;
    live[2] = p->fault;
    live[8] = c->iterm_pct;
    live[9] = c->ilim_code;
    put16(live + 10, c->ma);
    put16(live + 12, c->mv);
    put16(live + 14, c->warm_mv);
    live[16] = c->bus;
    live[17] = flags;
    live[18] = s ? s->charger_error : 0;
    live[19] = sensor_error >= 0 ? sensor_error : 0;
    if (event) {
        if (++event_id == 0) ++event_id;
        live[3] = event;
        put16(live + 4, event_id);
        live[6] = used;
        live[7] = 0;
        memcpy(header, live, DIAG_HEADER);
        for (unsigned int i = 0; i < used; ++i) {
            frozen[i] = ring[(head + DIAG_PRE - used + i) % DIAG_PRE];
        }
        frozen[used] = row;
    } else if (event_id && header[7] < DIAG_POST) {
        ++header[7];
        frozen[header[6] + header[7]] = row;
    }
    memcpy(live + 3, header + 3, 5);
    ring[head] = row;
    head = (head + 1) % DIAG_PRE;
    if (used < DIAG_PRE) used++;
}

const uint8_t *diag_capture_row(unsigned int index)
{
    if (!event_id || header[7] != DIAG_POST ||
        index >= header[6] + 1U + DIAG_POST) return NULL;
    return frozen[index].data;
}

size_t diag_page(unsigned int page, uint8_t *dst)
{
    if (page >= DIAG_PAGES || !event_id || header[7] != DIAG_POST) return 0;
    unsigned int first = page * DIAG_PER_PAGE;
    unsigned int count = header[6] + 1 + DIAG_POST;
    if (first >= count) return 0;
    count -= first;
    if (count > DIAG_PER_PAGE) count = DIAG_PER_PAGE;
    memcpy(dst, header, DIAG_HEADER);
    memcpy(dst + DIAG_HEADER, &frozen[first], count * DIAG_ROW);
    return DIAG_HEADER + count * DIAG_ROW;
}
