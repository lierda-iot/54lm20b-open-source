#include "cat1_at.h"
#include <string.h>

static const char *const commands[] = {
    [PROBE] = "AT", [ECHO_OFF] = "ATE0", [SIM_QUERY] = "AT+CPIN?",
    [REG_QUERY] = "AT+CEREG?", [SIGNAL_QUERY] = "AT+CSQ",
    [SHUTDOWN] = "AT+QPOWD=1"
};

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

static void fail(struct cat1_at *at, int64_t now)
{
    at->waiting = false;
    at->signal = CAT1_ERROR;
    if (++at->failures >= 5) at->cmd = SHUTDOWN;
    at->due = now + 1000;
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
        fail(at, now);
    }
    if (stop) at->cmd = SHUTDOWN;
    if (now < at->due && at->cmd != SHUTDOWN) return NULL;
    at->waiting = true;
    at->value = -1;
    at->deadline = now + (at->cmd == SHUTDOWN ? 65000 : 2000);
    return commands[at->cmd];
}

void cat1_at_line(struct cat1_at *at, int64_t now, const char *line)
{
    if (!strcmp(line, "POWERED DOWN")) {
        if (at->cmd != SHUTDOWN) at->signal = CAT1_ERROR;
        at->done = at->confirmed = true;
        return;
    }
    if (!at->waiting || at->cmd == SHUTDOWN || at->done) return;
    if (at->cmd == SIM_QUERY) {
        if (!strcmp(line, "+CPIN: READY")) at->value = 1;
        if (!strcmp(line, "+CME ERROR: 10") || !strcmp(line, "+CME ERROR: SIM not inserted") ||
            !strcmp(line, "+CPIN: NOT INSERTED")) {
            at->signal = CAT1_NO_SIM;
        } else if (!strcmp(line, "+CME ERROR: 11") || !strcmp(line, "+CME ERROR: 12") ||
                   !strcmp(line, "+CPIN: SIM PIN") || !strcmp(line, "+CPIN: SIM PUK")) {
            at->signal = CAT1_PIN;
        }
        if (at->signal == CAT1_NO_SIM || at->signal == CAT1_PIN) {
            at->waiting = false;
            at->cmd = SHUTDOWN;
            return;
        }
    }
    if (at->cmd == REG_QUERY && !strncmp(line, "+CEREG:", 7)) {
        int value = pair(line + 7, false);
        if (value >= 0) at->value = value;
    }
    if (at->cmd == SIGNAL_QUERY && !strncmp(line, "+CSQ:", 5))
        at->value = pair(line + 5, true);
    if (!strcmp(line, "ERROR") || !strncmp(line, "+CME ERROR:", 11)) {
        fail(at, now);
        return;
    }
    if (strcmp(line, "OK")) return;
    if (at->cmd >= SIM_QUERY && at->value < 0) {
        fail(at, now);
        return;
    }
    at->waiting = false;
    at->failures = 0;
    at->due = now;
    switch (at->cmd) {
    case PROBE: at->cmd = ECHO_OFF; break;
    case ECHO_OFF: at->cmd = SIM_QUERY; break;
    case SIM_QUERY: at->cmd = REG_QUERY; at->signal = CAT1_SEARCH; break;
    case REG_QUERY:
        at->registration = at->value;
        if (at->value == 1 || at->value == 5) {
            at->cmd = SIGNAL_QUERY;
        } else {
            at->online = false;
            at->csq = -1;
            at->signal = at->value == 3 ? CAT1_DENIED : CAT1_SEARCH;
            at->due = now + 5000;
        }
        break;
    case SIGNAL_QUERY:
        at->csq = at->value;
        at->online = true;
        at->signal = at->csq == 99 ? CAT1_UNKNOWN : at->csq < 8 ? CAT1_ONE :
                     at->csq < 15 ? CAT1_TWO : at->csq < 22 ? CAT1_THREE : CAT1_FOUR;
        at->cmd = REG_QUERY;
        at->due = now + 5000;
        break;
    case SHUTDOWN: break;
    }
}
