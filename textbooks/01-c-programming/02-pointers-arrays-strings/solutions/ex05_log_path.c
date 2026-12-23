/*
 * Exercise 5 - corrected make_log_path().
 *
 * The signature changes: the destination's size is a parameter (an array parameter cannot
 * carry it), and the function reports failure instead of producing a wrong path.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* ASCII-only lower-casing. tolower() from <ctype.h> requires its argument to be
 * representable as unsigned char (or EOF); passing a negative plain char is undefined. */
static char ascii_lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

/**
 * Build "<dir>/<lower-cased name>.log" in out[0 .. out_size-1].
 * @return true on success. On false (does not fit, or a NULL argument) `out` holds an
 *         empty string when out_size > 0, never a truncated path.
 */
bool make_log_path(char *out, size_t out_size, const char *dir, const char *name)
{
    if (out == NULL || out_size == 0) {
        return false;
    }
    out[0] = '\0';
    if (dir == NULL || name == NULL) {
        return false;
    }

    /* One call computes the needed length and does the bounded write. */
    int needed = snprintf(out, out_size, "%s/%s.log", dir, name);
    if (needed < 0 || (size_t)needed >= out_size) {
        out[0] = '\0';
        return false;
    }

    /* Lower-case only the name part, which starts after "<dir>/" and is strlen(name)
     * characters long. Lengths are computed once, outside the loop condition. */
    size_t start = strlen(dir) + 1;
    size_t len   = strlen(name);
    for (size_t i = 0; i < len; i++) {
        out[start + i] = ascii_lower(out[start + i]);
    }
    return true;
}

static int check(int cond, const char *what)
{
    if (!cond) {
        printf("FAIL: %s\n", what);
    }
    return cond ? 0 : 1;
}

int main(void)
{
    int  failures = 0;
    char out[24];

    failures += check(make_log_path(out, sizeof out, "/var/log", "Sensor7"), "fits");
    failures += check(strcmp(out, "/var/log/sensor7.log") == 0, "content");

    /* "/var/log/" (9) + 10 + ".log" (4) = 23 characters + NUL = 24: exact fit. */
    failures += check(make_log_path(out, sizeof out, "/var/log", "ABCDEFGHIJ"), "exact fit");
    failures += check(strcmp(out, "/var/log/abcdefghij.log") == 0, "exact fit content");

    /* One character more does not fit: no truncated path may be left behind. */
    failures += check(!make_log_path(out, sizeof out, "/var/log", "ABCDEFGHIJK"), "too long");
    failures += check(out[0] == '\0', "empty on failure");

    /* A name far longer than any internal buffer, and bytes above 0x7F. */
    failures += check(!make_log_path(out, sizeof out, "/d",
                                     "a-name-that-is-much-longer-than-sixteen-characters"),
                      "very long name");
    failures += check(make_log_path(out, sizeof out, "/d", "T\xC3\x89MP"), "non-ASCII bytes");
    failures += check(strcmp(out, "/d/t\xC3\x89mp.log") == 0, "non-ASCII untouched");

    failures += check(!make_log_path(out, 0, "/d", "x"), "size 0");
    failures += check(!make_log_path(NULL, 10, "/d", "x"), "NULL out");
    failures += check(!make_log_path(out, sizeof out, NULL, "x"), "NULL dir");

    puts(failures == 0 ? "ex05: PASS" : "ex05: FAIL");
    return failures == 0 ? 0 : 1;
}
