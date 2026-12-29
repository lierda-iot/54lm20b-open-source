#include "nmea_parser.h"
#include <string.h>

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static int number(const char *s)
{
    if (!*s) return -1;
    int v = 0;
    while (*s) {
        if (*s < '0' || *s > '9' || v > 999) return -1;
        v = v * 10 + *s++ - '0';
    }
    return v;
}

/* Convert ddmm.mmmmm / dddmm.mmmmm to signed degrees scaled by 10^7. */
static bool coordinate(const char *value, const char *hem, bool lat, int32_t *out)
{
    if (!hem[0] || hem[1] || !strchr(lat ? "NS" : "EW", hem[0])) return false;
    int deg = 0;
    for (int i = 0; i < (lat ? 2 : 3); ++i) {
        if (*value < '0' || *value > '9') return false;
        deg = deg * 10 + *value++ - '0';
    }
    if (value[0] < '0' || value[0] > '5' || value[1] < '0' || value[1] > '9')
        return false;
    int minute = (value[0] - '0') * 10 + value[1] - '0';
    value += 2;
    int fraction = 0, scale = 1000000;
    if (*value) {
        if (*value++ != '.' || !*value) return false;
        while (*value) {
            if (*value < '0' || *value > '9') return false;
            fraction += (*value++ - '0') * scale;
            scale /= 10;
        }
    }
    int limit = lat ? 90 : 180;
    if (deg > limit || (deg == limit && (minute || fraction))) return false;
    int32_t result = deg * 10000000 + (minute * 10000000 + fraction + 30) / 60;
    *out = (*hem == 'S' || *hem == 'W') ? -result : result;
    return true;
}

static bool parse_gsv(char **f, unsigned count, struct liot_gnss_event *e)
{
    if (count < 4 || count > 21) return false;
    int pages = number(f[1]), page = number(f[2]), visible = number(f[3]);
    if (page < 1 || page > pages || pages > 99 || visible < 0 || visible > 255)
        return false;
    /* Four fields per satellite, optionally followed by a signal ID. */
    if ((count - 4) % 4 > 1) return false;
    e->type = LIOT_GSV;
    e->pages = pages;
    e->page = page;
    e->satellites = visible;
    for (unsigned i = 7; i < count; i += 4) {
        if (!*f[i] || !*f[i-3]) continue;
        int cn = number(f[i]);
        if (cn < 0 || cn > 99) return false;
        e->cn0[(i-7)/4] = cn;
    }
    return true;
}

bool nmea_parse(const char *line, struct liot_gnss_event *e)
{
    if (!line || !e || *line != '$') return false;
    const char *end = strchr(line, '*');
    if (!end || end-line < 7 || end-line >= NMEA_CAPACITY || strlen(end+1) != 2)
        return false;
    int hi = hex_digit(end[1]), lo = hex_digit(end[2]);
    unsigned sum = 0;
    for (const char *p = line+1; p < end; ++p) sum ^= (uint8_t)*p;
    if (hi < 0 || lo < 0 || sum != (unsigned)(hi*16 + lo)) return false;
    if (line[1] < 'A' || line[1] > 'Z' || line[2] < 'A' || line[2] > 'Z' ||
        line[6] != ',') return false;

    /* Preserve empty fields and keep the original sentence for optional tracing. */
    char copy[NMEA_CAPACITY], *f[22] = {copy};
    memcpy(copy, line, end-line);
    copy[end-line] = 0;
    unsigned count = 1;
    for (char *p = copy; *p; ++p) {
        if (*p != ',') continue;
        if (count == sizeof(f)/sizeof(f[0])) return false;
        *p = 0;
        f[count++] = p+1;
    }
    *e = (struct liot_gnss_event){.talker = (line[1] << 8) | line[2]};
    const char *kind = f[0]+3;
    if (!strcmp(kind, "GSV")) return parse_gsv(f, count, e);
    if (!strcmp(kind, "GSA")) {
        if (count < 18 || count > 19 || (strcmp(f[1], "A") && strcmp(f[1], "M")) ||
            f[2][0] < '1' || f[2][0] > '3' || f[2][1]) return false;
        e->type = LIOT_GSA;
        e->indicator = f[2][0];
        return true; /* Diagnostic only. GSA carries no position. */
    }
    unsigned i;
    if (!strcmp(kind, "GGA") && count >= 10) {
        int quality = number(f[6]), used = number(f[7]);
        if (quality < 0 || quality > 8 || used > 255 || (*f[7] && used < 0)) return false;
        e->type = LIOT_GGA;
        e->indicator = '0' + quality;
        e->satellites = used > 0 ? used : 0;
        e->fix = quality >= 1 && quality <= 5 && used > 0;
        i = 2;
    } else if (!strcmp(kind, "RMC") && count >= 10) {
        if (strcmp(f[2], "A") && strcmp(f[2], "V")) return false;
        e->type = LIOT_RMC;
        e->indicator = f[2][0];
        e->fix = *f[2] == 'A';
        if (count > 12 && *f[12] && strchr("NEMS", *f[12])) e->fix = false;
        i = 3;
    } else {
        return false;
    }
    return !e->fix || (coordinate(f[i], f[i+1], true, &e->latitude_e7) &&
                       coordinate(f[i+2], f[i+3], false, &e->longitude_e7));
}
