#include "timefmt.h"

#include <stdio.h>

#define SECONDS_PER_DAY 86400u

const char *tf_clock(uint32_t epoch_s, char out[TF_CLOCK_LEN])
{
    uint32_t sod = epoch_s % SECONDS_PER_DAY;   /* seconds of day; epoch days have no leap seconds */

    snprintf(out, TF_CLOCK_LEN, "%02u:%02u:%02u",
             (unsigned)(sod / 3600u), (unsigned)((sod / 60u) % 60u), (unsigned)(sod % 60u));
    return out;
}

const char *tf_span(uint32_t seconds, char out[TF_SPAN_LEN])
{
    uint32_t hours = seconds / 3600u;

    if (hours > 999u) {
        /* A single log file never spans this long; show a saturated value instead of
         * a column that no longer lines up. */
        snprintf(out, TF_SPAN_LEN, "999:59:59");
        return out;
    }
    snprintf(out, TF_SPAN_LEN, "%03u:%02u:%02u",
             (unsigned)hours, (unsigned)((seconds / 60u) % 60u), (unsigned)(seconds % 60u));
    return out;
}

static int two_digits(const char *p, unsigned limit, unsigned *out)
{
    if (p[0] < '0' || p[0] > '9' || p[1] < '0' || p[1] > '9') {
        return -1;
    }
    unsigned v = (unsigned)(p[0] - '0') * 10u + (unsigned)(p[1] - '0');
    if (v >= limit) {
        return -1;
    }
    *out = v;
    return 0;
}

int tf_parse_clock(const char *text, uint32_t *seconds_out)
{
    unsigned h, m, s;

    if (text == NULL || seconds_out == NULL) {
        return -1;
    }
    /* Check the length first so the fixed offsets below never read past the terminator. */
    for (int i = 0; i < 8; i++) {
        if (text[i] == '\0') {
            return -1;
        }
    }
    if (text[8] != '\0' || text[2] != ':' || text[5] != ':') {
        return -1;
    }
    if (two_digits(text, 24u, &h) != 0 || two_digits(text + 3, 60u, &m) != 0 ||
        two_digits(text + 6, 60u, &s) != 0) {
        return -1;
    }
    *seconds_out = h * 3600u + m * 60u + s;
    return 0;
}
