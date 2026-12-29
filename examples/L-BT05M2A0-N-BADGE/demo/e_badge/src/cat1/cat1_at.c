#include "cat1_at.h"
#include <string.h>

static const char *const commands[] = {
    [BAUD_CHECK] = "AT",
    [ERROR_CODES] = "AT+CMEE=1",
    [SLOT_READ] = "AT+QSIMDET?", [SLOT_ENABLE] = "AT+QSIMDET=1,1",
    [SLOT_STATUS] = "AT+QSIMSTAT?",
    [SIM_CONFIG] = "AT%SIMCFG?", [SIM_VERIFY] = "AT%SIMCFG?",
    [SIM_DETECT] = "AT%SIMCFG=\"SimPresenceDetect\",1",
    [SIM_PERIOD] = "AT%SIMCFG=\"SimPreDetectPeriod\",2",
    [PROBE] = "AT", [ECHO_OFF] = "ATE0", [SIM_QUERY] = "AT+CPIN?",
    [REG_QUERY] = "AT+CEREG?", [SIGNAL_QUERY] = "AT+CSQ",
    [SHUTDOWN] = "AT+QPOWD=1"
};

/* Same BADGE startup sequence as cat1_ppp_websocket. No sleeps in the
 * system work queue: keep sampling the rails during all guard intervals. */
enum {
    UART_SETTLE_MS = 200, ESCAPE_GUARD_MS = 1100, POST_ESCAPE_MS = 200,
    RESET_WAIT_MS = 2000, RDY_TIMEOUT_MS = 1500, BAUD_TIMEOUT_MS = 800,
    AT_TIMEOUT_MS = 2000, SHUTDOWN_MS = 65000, POLL_MS = 2000
};
static const uint32_t rates[] = {115200, 921600, 460800, 230400, 57600, 9600};

void cat1_at_init(struct cat1_at *at, int64_t uart_ready_ms)
{
    *at = (struct cat1_at){
        .cmd = ESCAPE, .signal = CAT1_SEARCH, .csq = -1, .registration = -1,
        .due = uart_ready_ms + UART_SETTLE_MS + ESCAPE_GUARD_MS,
        .detect = -1, .period = -1
    };
}

uint32_t cat1_at_baud(const struct cat1_at *at)
{
    return rates[at->rate_index];
}

static int number(const char **p)
{
    const char *s = *p;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s < '0' || *s > '9') return -1;
    int n = 0;
    while (*s >= '0' && *s <= '9') {
        n = n * 10 + *s++ - '0';
        if (n > 255) return -1;
    }
    while (*s == ' ' || *s == '\t') ++s;
    *p = s;
    return n;
}

/* Only accept query replies with two numeric fields. Ignore one-field URCs. */
static int pair(const char *p, bool signal)
{
    int a = number(&p);
    if (a < 0 || *p++ != ',') return -1;
    int b = number(&p);
    if (b < 0) return -1;
    if (!signal) return a <= 5 && (!*p || *p == ',') ? b : -1;
    return !*p && (a <= 31 || a == 99) && (b <= 7 || b == 99) ? a : -1;
}

/* CON2's normally closed CD contact releases SIM1_DET on insertion.
 * Accept only a complete (enabled, insert level) read, never a test list. */
static int slot_config(const char *p)
{
    int enabled = number(&p);
    if (enabled < 0 || enabled > 1 || *p++ != ',') return -1;
    int level = number(&p);
    if (level < 0 || level > 1 || *p) return -1;
    return enabled * 2 + level;
}

/* Configuration commands are optional. Never write a key unless the
 * matching read command reported it and completed successfully. */
static void configured(struct cat1_at *at, int64_t now, bool ok)
{
    at->waiting = false;
    at->due = now;
    switch (at->cmd) {
    case ERROR_CODES:
        at->cmd = SLOT_READ;
        break;
    case SLOT_READ:
        at->slot_status = ok && at->value >= 0;
        if (ok && at->value >= 0 && at->value != 3 && !at->slot_attempted) {
            at->slot_attempted = true;
            at->cmd = SLOT_ENABLE;
        } else {
            at->ec_config = false;
            at->cmd = SIM_CONFIG;
        }
        break;
    case SLOT_ENABLE:
        /* Some firmware applies the setting on reboot. One reset at most,
         * even if the next read returns the old setting. */
        if (ok) {
            at->cmd = MODEM_RESET;
            at->recovered = false;
            at->due = now + UART_SETTLE_MS;
        } else {
            at->cmd = SIM_CONFIG;
        }
        break;
    case SIM_CONFIG:
        if ((!ok || at->detect < 0) && !at->ec_config) {
            at->ec_config = true;
        } else if (ok && at->detect == 0) {
            at->cmd = SIM_DETECT;
        } else if (ok && at->detect == 1 && at->period > 2) {
            at->cmd = SIM_PERIOD;
        } else {
            at->cmd = SIM_QUERY;
        }
        break;
    case SIM_DETECT:
        at->cmd = ok && at->period > 2 ? SIM_PERIOD : SIM_VERIFY;
        break;
    case SIM_PERIOD:
        at->cmd = SIM_VERIFY;
        break;
    case SLOT_STATUS:
        /* Some versions implement QSIMDET without QSIMSTAT. */
        if (!ok || at->value < 0) at->slot_status = false;
        at->cmd = SIM_QUERY;
        break;
    default:
        at->cmd = SIM_QUERY;
        break;
    }
}

static void invalidate_signal(struct cat1_at *at, enum cat1_signal state)
{
    at->online = false;
    at->csq = at->registration = -1;
    at->signal = state;
}

static void poll_sim(struct cat1_at *at, int64_t now, enum cat1_signal state)
{
    invalidate_signal(at, state);
    at->waiting = false;
    at->failures = 0;
    at->cmd = state == CAT1_NO_SIM && at->slot_status ? SLOT_STATUS : SIM_QUERY;
    at->due = now + POLL_MS;
}

static void fail(struct cat1_at *at, int64_t now, bool timeout)
{
    if ((at->cmd >= ERROR_CODES && at->cmd <= SIM_VERIFY) || at->cmd == SLOT_STATUS) {
        configured(at, now, false);
        return;
    }
    at->waiting = false;
    ++at->failures;
    if (at->cmd == PROBE || at->cmd == ECHO_OFF || at->cmd == BAUD_CHECK) {
        if (!at->recovered) {
            at->recovered = true;
            at->cmd = ESCAPE;
            at->due = now + ESCAPE_GUARD_MS;
            return;
        }
        /* Only silence warrants scanning. An explicit ERROR is intelligible. */
        if (timeout && at->rate_index + 1U < sizeof(rates) / sizeof(rates[0])) {
            ++at->rate_index;
            at->cmd = BAUD_CHECK;
            at->due = now + UART_SETTLE_MS;
            return;
        }
        if (timeout) at->rate_index = 0; /* Shutdown at the board default. */
        at->signal = CAT1_ERROR;
        at->cmd = SHUTDOWN;
        at->due = now + UART_SETTLE_MS;
        return;
    }
    /* Some firmware reports a bare ERROR while the slot is empty. Keep
     * polling a responsive modem and retire the old bars immediately. */
    invalidate_signal(at, !timeout || at->failures >= 3 ? CAT1_ERROR : CAT1_SEARCH);
    if (!timeout) at->failures = 0;
    at->cmd = at->failures >= 5 ? SHUTDOWN : SIM_QUERY;
    at->due = at->cmd == SHUTDOWN ? now : now + POLL_MS;
}

const char *cat1_at_next(struct cat1_at *at, int64_t now, bool stop)
{
    if (at->done) return NULL;
    if (at->waiting) {
        if (now < at->deadline) return NULL;
        if (at->cmd == SHUTDOWN) {
            at->done = true;
            return NULL;
        }
        at->waiting = false;
        if (!stop) fail(at, now, true);
    }
    if (at->cmd == WAIT_RDY) {
        if (now < at->due || (!at->ready && now < at->deadline)) return NULL;
        at->cmd = PROBE;
    }
    if (stop && at->cmd != SHUTDOWN) {
        /* Respect the quiet period immediately after a raw escape. */
        if ((at->cmd == MODEM_RESET || at->cmd == PROBE) && now < at->due)
            return NULL;
        at->cmd = SHUTDOWN;
        at->due = now;
    }
    if (now < at->due) return NULL;
    if (at->cmd == ESCAPE) {
        at->cmd = at->recovered ? PROBE : MODEM_RESET;
        at->due = now + POST_ESCAPE_MS;
        return "+++";
    }
    if (at->cmd == MODEM_RESET) {
        at->ready = false;
        at->cmd = WAIT_RDY;
        at->due = now + RESET_WAIT_MS;
        at->deadline = at->due + RDY_TIMEOUT_MS;
        return "AT+ECRST";
    }
    at->waiting = true;
    at->value = -1;
    at->deadline = now + (at->cmd == SHUTDOWN ? SHUTDOWN_MS :
                          at->cmd == BAUD_CHECK ? BAUD_TIMEOUT_MS : AT_TIMEOUT_MS);
    if (at->cmd == SIM_CONFIG || at->cmd == SIM_VERIFY) {
        at->detect = at->period = -1;
        at->lowercase_period = false;
        if (at->ec_config) return "AT+ECSIMCFG?";
    }
    if (at->ec_config && at->cmd == SIM_DETECT) return "AT+ECSIMCFG=\"SimPresenceDetect\",1";
    if (at->ec_config && at->cmd == SIM_PERIOD)
        return at->lowercase_period ? "AT+ECSIMCFG=\"simPreDetectPeriod\",2" :
                                      "AT+ECSIMCFG=\"SimPreDetectPeriod\",2";
    return commands[at->cmd];
}

static bool field_is(const char *p, const char *value)
{
    while (*p == ' ') ++p;
    if (*p != '"') return !strcmp(p, value);
    size_t len = strlen(value);
    return !strncmp(p + 1, value, len) && !strcmp(p + 1 + len, "\"");
}

static int sim_option(const char *line, const char *key)
{
    /* EC firmware can put multiple quoted key/value pairs on one line. */
    const char *p = strstr(line, key);
    if (!p) return -1;
    p += strlen(key);
    while (*p == ' ') ++p;
    if (*p != ',') return -1;
    ++p;
    int value = number(&p);
    return !*p || *p == ',' ? value : -1;
}

static void read_sim_options(struct cat1_at *at, const char *line)
{
    int detect = sim_option(line, "\"SimPresenceDetect\"");
    if (detect == 0 || detect == 1) at->detect = detect;
    int period = sim_option(line, "\"SimPreDetectPeriod\"");
    if (period < 0 && at->ec_config) {
        period = sim_option(line, "\"simPreDetectPeriod\"");
        if (period >= 0) at->lowercase_period = true;
    }
    if (period >= 1 && period <= 30) at->period = period;
}

/* CPIN can arrive unsolicited, including between a CSQ payload and its OK.
 * Cancel that transaction so a late OK cannot restore the previous bars. */
static bool sim_event(struct cat1_at *at, int64_t now, const char *line)
{
    bool pin = !strncmp(line, "+CPIN:", 6);
    if (!pin && strncmp(line, "+CME ERROR:", 11)) return false;
    const char *p = line + (pin ? 6 : 11);
    if (pin && field_is(p, "READY")) {
        if (at->waiting && at->cmd == SIM_QUERY) {
            at->value = 1;
        } else if (!at->online) {
            poll_sim(at, now, CAT1_SEARCH);
            at->due = now + 200;
        }
        return true;
    }
    if (field_is(p, "SIM REMOVED") || field_is(p, "NOT INSERTED") || field_is(p, "SIM not inserted") ||
        field_is(p, "SIM NOT INSERTED") || (!pin && field_is(p, "10"))) {
        poll_sim(at, now, CAT1_NO_SIM);
    } else if (field_is(p, "SIM PIN") || field_is(p, "SIM PUK") ||
               (!pin && (field_is(p, "11") || field_is(p, "12")))) {
        poll_sim(at, now, CAT1_PIN);
    } else if (field_is(p, "NOT READY") || field_is(p, "SIM busy") ||
               field_is(p, "SIM failure") || (!pin && (field_is(p, "13") || field_is(p, "14")))) {
        poll_sim(at, now, CAT1_SEARCH);
    } else {
        return false;
    }
    return true;
}

void cat1_at_line(struct cat1_at *at, int64_t now, const char *line)
{
    /* During the requested reboot only RDY is relevant. A shutdown banner
     * here is not an acknowledgement of a user-requested power off. */
    if (at->cmd == WAIT_RDY) {
        if (!strcmp(line, "RDY")) at->ready = true;
        return;
    }
    if (!strcmp(line, "POWERED DOWN")) {
        if (at->cmd != SHUTDOWN) at->signal = CAT1_ERROR;
        at->done = at->confirmed = true;
        return;
    }
    if (at->cmd == SHUTDOWN || at->done) return;
    if (at->cmd >= SIM_QUERY && !strcmp(line, "RDY")) {
        /* A runtime modem reboot invalidates cached SIM and network state.
         * Reapply session options without issuing another reset. */
        poll_sim(at, now, CAT1_SEARCH);
        at->cmd = ECHO_OFF;
        at->recovered = false;
        at->due = now + UART_SETTLE_MS;
        return;
    }
    if (at->cmd >= SIM_QUERY && (at->cmd != SLOT_STATUS || !strncmp(line, "+CPIN:", 6)) &&
        sim_event(at, now, line)) return;
    if (!at->waiting) return;
    bool error = !strcmp(line, "ERROR") || !strncmp(line, "+CME ERROR:", 11);
    if ((at->cmd >= ERROR_CODES && at->cmd <= SIM_VERIFY) || at->cmd == SLOT_STATUS) {
        if (at->cmd == SLOT_STATUS && !strncmp(line, "+QSIMSTAT:", 10))
            at->value = pair(line + 10, false);
        if (at->cmd == SLOT_READ && !strncmp(line, "+QSIMDET:", 9))
            at->value = slot_config(line + 9);
        if ((at->cmd == SIM_CONFIG || at->cmd == SIM_VERIFY) &&
            (at->ec_config ? !strncmp(line, "+ECSIMCFG:", 10) : !strncmp(line, "%SIMCFG:", 8)))
            read_sim_options(at, line);
        if (error || !strcmp(line, "OK")) configured(at, now, !error);
        return;
    }
    if (at->cmd == REG_QUERY && !strncmp(line, "+CEREG:", 7)) {
        int value = pair(line + 7, false);
        if (value >= 0) at->value = value;
    }
    if (at->cmd == SIGNAL_QUERY && !strncmp(line, "+CSQ:", 5))
        at->value = pair(line + 5, true);
    if (error) {
        fail(at, now, false);
        return;
    }
    if (strcmp(line, "OK")) return;
    if (at->cmd >= SIM_QUERY && at->value < 0) {
        fail(at, now, false);
        return;
    }
    at->waiting = false;
    at->failures = 0;
    at->due = now;
    switch (at->cmd) {
    case BAUD_CHECK: at->cmd = PROBE; break;
    case PROBE: at->cmd = ECHO_OFF; break;
    case ECHO_OFF: at->cmd = ERROR_CODES; break;
    case SIM_QUERY:
        at->cmd = REG_QUERY;
        if (!at->online) at->signal = CAT1_SEARCH;
        break;
    case REG_QUERY:
        at->registration = at->value;
        if (at->value == 1 || at->value == 5) {
            at->cmd = SIGNAL_QUERY;
        } else {
            at->online = false;
            at->csq = -1;
            at->signal = at->value == 3 ? CAT1_DENIED : CAT1_SEARCH;
            at->cmd = SIM_QUERY;
            at->due = now + POLL_MS;
        }
        break;
    case SIGNAL_QUERY:
        at->csq = at->value;
        at->online = true;
        at->signal = at->csq == 99 ? CAT1_UNKNOWN : at->csq < 8 ? CAT1_ONE :
                     at->csq < 15 ? CAT1_TWO : at->csq < 22 ? CAT1_THREE : CAT1_FOUR;
        at->cmd = SIM_QUERY;
        at->due = now + POLL_MS;
        break;
    case ERROR_CODES: case SLOT_READ: case SLOT_ENABLE: case SLOT_STATUS:
    case SIM_CONFIG: case SIM_DETECT: case SIM_PERIOD: case SIM_VERIFY: break;
    case ESCAPE: case MODEM_RESET: case WAIT_RDY: case SHUTDOWN: break;
    }
}
