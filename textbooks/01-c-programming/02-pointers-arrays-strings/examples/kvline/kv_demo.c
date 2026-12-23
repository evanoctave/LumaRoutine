/*
 * kv_demo.c - parse a block of `key = value` text with the span functions and apply it to
 * a settings struct, rejecting everything that is not exactly right.
 *
 * The input is deliberately held in an array with NO room for a terminating NUL, to show
 * that nothing in the parser depends on one. Under `make SAN=1` a single byte read past
 * that array is an AddressSanitizer report.
 */
#include "span.h"

#include <stdio.h>
#include <string.h>

struct settings {
    char name[16];
    long baud;
    long addr;
    long retries;
};

#define INPUT_TEXT                              \
    "# bench power supply\r\n"                  \
    "name    = psu-rack-b\r\n"                  \
    "baud=115200\n"                             \
    "\n"                                        \
    "addr    = 0x48      # I2C address\n"       \
    "retries = 3x\n"                            \
    "timeout\n"                                 \
    "2fast   = 1\n"                             \
    "baud    = 99999999999999999999\n"          \
    "name    = a-name-that-is-far-too-long\n"   \
    "retries = 5"

/* Precision of %.*s must be an int. Lines here are short; clamp anyway. */
static int as_precision(size_t len)
{
    return len > 60 ? 60 : (int)len;
}

static const char *num_status_name(num_status_t st)
{
    switch (st) {
    case NUM_OK:       return "ok";
    case NUM_EMPTY:    return "empty";
    case NUM_BAD_CHAR: return "not a number";
    case NUM_RANGE:    return "out of range for long";
    case NUM_TOO_LONG: return "too many characters";
    }
    return "unknown";
}

/* Convert `value`, check it against [lo, hi], store it. Returns a message, or NULL on
 * success. */
static const char *set_long(span_t value, long lo, long hi, long *field)
{
    long         v  = 0;
    num_status_t st = span_to_long(value, 0, &v);

    if (st != NUM_OK) {
        return num_status_name(st);
    }
    if (v < lo || v > hi) {
        return "outside the allowed range";
    }
    *field = v;
    return NULL;
}

static const char *apply(struct settings *cfg, span_t key, span_t value)
{
    if (span_eq_cstr(key, "name")) {
        return span_copy_cstr(value, cfg->name, sizeof cfg->name) ? NULL
                                                                  : "longer than 15 characters";
    }
    if (span_eq_cstr(key, "baud")) {
        return set_long(value, 1200, 1000000, &cfg->baud);
    }
    if (span_eq_cstr(key, "addr")) {
        return set_long(value, 0x08, 0x77, &cfg->addr);
    }
    if (span_eq_cstr(key, "retries")) {
        return set_long(value, 0, 10, &cfg->retries);
    }
    return "unknown key";
}

int main(void)
{
    /* sizeof(INPUT_TEXT) counts the literal's NUL; the array is one byte smaller and
     * memcpy copies exactly the characters, so no terminator is stored anywhere. */
    char input[sizeof(INPUT_TEXT) - 1];
    memcpy(input, INPUT_TEXT, sizeof input);

    struct settings cfg  = {.name = "unnamed", .baud = 9600, .addr = 0x08, .retries = 1};
    span_t          rest = span_make(input, sizeof input);
    span_t          line;
    unsigned        lineno = 0, applied = 0, rejected = 0;

    while (span_next_line(&rest, &line)) {
        span_t      key, value;
        kv_status_t st = kv_parse_line(line, &key, &value);

        lineno++;
        if (st == KV_BLANK) {
            continue;
        }
        if (st != KV_PAIR) {
            printf("line %2u: %-17s | %.*s\n", lineno, kv_status_name(st),
                   as_precision(line.len), line.ptr);
            rejected++;
            continue;
        }

        const char *problem = apply(&cfg, key, value);
        if (problem != NULL) {
            printf("line %2u: rejected %.*s: %s | %.*s\n", lineno, as_precision(key.len),
                   key.ptr, problem, as_precision(value.len), value.ptr);
            rejected++;
        } else {
            printf("line %2u: set %.*s = %.*s\n", lineno, as_precision(key.len), key.ptr,
                   as_precision(value.len), value.ptr);
            applied++;
        }
    }

    printf("%u lines, %u applied, %u rejected\n", lineno, applied, rejected);
    printf("name=\"%s\" baud=%ld addr=0x%02lx retries=%ld\n", cfg.name, cfg.baud,
           (unsigned long)cfg.addr, cfg.retries);
    return 0;
}
