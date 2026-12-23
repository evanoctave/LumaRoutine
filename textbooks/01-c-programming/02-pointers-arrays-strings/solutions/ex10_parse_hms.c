/*
 * Exercise 10 - parse "H:M:S" with strtoul and full error checking.
 */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

/* Parse one field: 1 or 2 decimal digits, value <= max. On success *end is the first
 * character after the digits. */
static bool parse_field(const char *s, unsigned max, unsigned *out, const char **end)
{
    /* strtoul itself would accept leading white space, '+', and even '-' (the result is
     * then negated as an unsigned value). Insisting on a digit first rules all of that
     * out before strtoul sees the text. */
    if (s[0] < '0' || s[0] > '9') {
        return false;
    }

    char *stop = NULL;
    errno      = 0;
    unsigned long v = strtoul(s, &stop, 10);

    if (errno == ERANGE) {
        return false; /* absurdly long digit run */
    }
    if (stop - s > 2) {
        return false; /* more than two digits, e.g. "007" */
    }
    if (v > max) {
        return false;
    }
    *out = (unsigned)v;
    *end = stop;
    return true;
}

/**
 * Parse "H:M:S" (each field 1-2 digits; 0-23, 0-59, 0-59) with nothing before, between
 * or after. Outputs are written only on success.
 */
bool parse_hms(const char *s, unsigned *h, unsigned *m, unsigned *sec)
{
    unsigned    hh, mm, ss;
    const char *p = s;

    if (s == NULL || h == NULL || m == NULL || sec == NULL) {
        return false;
    }
    if (!parse_field(p, 23, &hh, &p) || *p != ':') {
        return false;
    }
    p++;
    if (!parse_field(p, 59, &mm, &p) || *p != ':') {
        return false;
    }
    p++;
    if (!parse_field(p, 59, &ss, &p) || *p != '\0') {
        return false;
    }
    *h   = hh;
    *m   = mm;
    *sec = ss;
    return true;
}

static int expect_ok(const char *text, unsigned eh, unsigned em, unsigned es)
{
    unsigned h = 99, m = 99, s = 99;

    if (!parse_hms(text, &h, &m, &s) || h != eh || m != em || s != es) {
        printf("FAIL: \"%s\" should parse as %u:%u:%u\n", text, eh, em, es);
        return 1;
    }
    return 0;
}

static int expect_bad(const char *text)
{
    unsigned h = 99, m = 99, s = 99;

    if (parse_hms(text, &h, &m, &s) || h != 99 || m != 99 || s != 99) {
        printf("FAIL: \"%s\" should be rejected with outputs untouched\n", text);
        return 1;
    }
    return 0;
}

int main(void)
{
    static const char *const bad[] = {
        "",          "12",        "12:34",      "12:34:",     ":34:56",    "12::56",
        "24:00:00",  "12:60:00",  "12:00:60",   "12:34:56 ",  " 12:34:56", "12:34:56x",
        "12: 34:56", "+1:02:03",  "-1:02:03",   "12:-3:56",   "1a:00:00",  "012:00:00",
        "-0:00:00",
        "12:34:567", "12.34.56",  "12:34:56:78", "99999999999999999999999:00:00",
    };
    int failures = 0;

    failures += expect_ok("00:00:00", 0, 0, 0);
    failures += expect_ok("23:59:59", 23, 59, 59);
    failures += expect_ok("7:05:09", 7, 5, 9);
    failures += expect_ok("7:5:9", 7, 5, 9);
    failures += expect_ok("08:09:09", 8, 9, 9); /* leading 0 must not mean octal */

    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        failures += expect_bad(bad[i]);
    }

    puts(failures == 0 ? "ex10: PASS" : "ex10: FAIL");
    return failures == 0 ? 0 : 1;
}
