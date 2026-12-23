/*
 * test_msg.c - boundary tests and a deterministic pseudo-random sweep for
 * msg_parse(). Every input lives in a heap block of its exact size, so a
 * one-byte over-read is visible to AddressSanitizer (make SAN=1 test).
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "msg.h"

static int failures;

static void expect(const uint8_t *src, size_t n, msg_status_t want, int line)
{
    uint8_t *copy = malloc(n ? n : 1);
    msg_t out;
    if (copy == NULL) {
        exit(2);
    }
    memcpy(copy, src, n);
    msg_status_t got = msg_parse(copy, n, &out);
    if (got != want) {
        printf("FAIL line %d: got %d, want %d\n", line, (int)got, (int)want);
        failures++;
    }
    free(copy);
}

/* Build a valid message with `len` payload bytes; returns its total size. */
static size_t build(uint8_t *dst, size_t len)
{
    uint8_t sum = 0;
    dst[0] = 7;
    dst[1] = (uint8_t)(len & 0xFFu);
    dst[2] = (uint8_t)(len >> 8);
    for (size_t i = 0; i < len; i++) {
        dst[3 + i] = (uint8_t)i;
    }
    for (size_t i = 0; i < 3 + len; i++) {
        sum = (uint8_t)(sum + dst[i]);
    }
    dst[3 + len] = sum;
    return len + MSG_OVERHEAD;
}

int main(void)
{
    uint8_t m[MSG_MAX_PAYLOAD + 1 + MSG_OVERHEAD];

    for (size_t len = 0; len <= MSG_MAX_PAYLOAD; len++) {
        size_t total = build(m, len);
        expect(m, total, MSG_OK, __LINE__);
        for (size_t cut = 0; cut < total; cut++) {
            expect(m, cut, MSG_ERR_SHORT, __LINE__);
        }
    }
    expect(m, build(m, MSG_MAX_PAYLOAD + 1), MSG_ERR_TOO_LONG, __LINE__);

    /* every 16-bit declared length against a short buffer */
    for (uint32_t len = 5; len <= 0xFFFFu; len++) {
        const uint8_t h[8] = {1, (uint8_t)(len & 0xFFu), (uint8_t)(len >> 8)};
        expect(h, sizeof h,
               len > MSG_MAX_PAYLOAD ? MSG_ERR_TOO_LONG : MSG_ERR_SHORT,
               __LINE__);
    }

    /* random bytes: only require that nothing is read out of bounds */
    uint32_t x = 2463534242u; /* xorshift32 seed: same inputs on every run */
    for (int it = 0; it < 20000; it++) {
        uint8_t r[80];
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        size_t n = x % sizeof r;
        for (size_t i = 0; i < n; i++) {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            r[i] = (uint8_t)x;
        }
        if (n > 2) {
            r[2] = 0; /* make plausible lengths common */
        }
        uint8_t *copy = malloc(n ? n : 1);
        msg_t out;
        if (copy == NULL) {
            return 2;
        }
        memcpy(copy, r, n);
        (void)msg_parse(copy, n, &out);
        free(copy);
    }

    printf("test_msg: %s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
