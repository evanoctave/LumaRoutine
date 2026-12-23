/* Acceptance tests. Do not edit. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <evlog.h>

static int failures;

#define CHECK(c)                                                \
    do {                                                        \
        if (!(c)) {                                             \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            failures++;                                         \
        }                                                       \
    } while (0)

static const uint8_t BOOT[] = {0xE7, 1, 5, 0x02, 0x01, 0x78, 0x56, 0x34, 0x12,
                               0x04, 0xEF, 0xBE, 0xAD, 0xDE};
static const uint8_t ALARM[] = {0xE7, 2, 5, 0x03, 0x01, 0x00, 0x00, 0x00, 0x80,
                                0x02, 0x9C, 0xFF, 0x52, 0x03};
static const uint8_t NOTE[] = {0xE7, 3, 2, 0x04, 0x01, 0x10, 0x00, 0x00, 0x00, 'o', 'k'};

/* Decode from a heap block of exactly n bytes so ASan sees any over-read. */
static enum ev_status decode_exact(const uint8_t *src, size_t n, struct event *e, size_t *used)
{
    uint8_t *p = malloc(n ? n : 1);
    if (p == NULL) {
        abort();
    }
    memcpy(p, src, n);
    enum ev_status st = ev_decode(p, n, e, used);
    free(p);
    return st;
}

static void test_vectors(void)
{
    struct event e;
    size_t used = 99;
    uint8_t out[EV_RECORD_MAX];

    memset(&e, 0, sizeof e);
    CHECK(decode_exact(BOOT, sizeof BOOT, &e, &used) == EV_OK);
    CHECK(used == sizeof BOOT && e.type == EV_BOOT && e.seq == 0x0102);
    CHECK(e.time_ms == 0x12345678u && e.as.boot.reset_cause == 4);
    CHECK(e.as.boot.boot_count == 0xDEADBEEFu);
    CHECK(ev_encode(&e, out, sizeof out) == sizeof BOOT && memcmp(out, BOOT, sizeof BOOT) == 0);

    memset(&e, 0, sizeof e);
    CHECK(decode_exact(ALARM, sizeof ALARM, &e, &used) == EV_OK);
    CHECK(e.type == EV_TEMP_ALARM && e.time_ms == 0x80000000u && e.as.alarm.sensor == 2);
    CHECK(e.as.alarm.temp_deci_c == -100 && e.as.alarm.limit_deci_c == 850);
    CHECK(ev_encode(&e, out, sizeof out) == sizeof ALARM && memcmp(out, ALARM, sizeof ALARM) == 0);

    memset(&e, 0, sizeof e);
    CHECK(decode_exact(NOTE, sizeof NOTE, &e, &used) == EV_OK);
    CHECK(e.type == EV_NOTE && e.as.note.len == 2 && memcmp(e.as.note.text, "ok", 2) == 0);
    CHECK(ev_encode(&e, out, sizeof out) == sizeof NOTE && memcmp(out, NOTE, sizeof NOTE) == 0);
}

static void test_rejects(void)
{
    struct event e, before;
    size_t used;
    uint8_t buf[64];

    memset(&e, 0x5A, sizeof e);
    memcpy(&before, &e, sizeof e);

    CHECK(decode_exact(BOOT, 0, &e, &used) == EV_END && used == 0);
    buf[0] = EV_ERASED;
    CHECK(decode_exact(buf, 1, &e, &used) == EV_END && used == 0);
    for (size_t n = 1; n < sizeof BOOT; n++) {
        CHECK(decode_exact(BOOT, n, &e, &used) == EV_TRUNCATED && used == 0);
    }

    memcpy(buf, BOOT, sizeof BOOT);
    buf[0] = 0x12;
    CHECK(decode_exact(buf, sizeof BOOT, &e, &used) == EV_CORRUPT && used == 0);
    buf[0] = EV_MARKER;
    buf[2] = 4; /* a boot payload is exactly 5 bytes */
    CHECK(decode_exact(buf, sizeof BOOT, &e, &used) == EV_CORRUPT && used == 0);
    buf[1] = EV_NOTE;
    buf[2] = EV_NOTE_MAX + 1;
    CHECK(decode_exact(buf, sizeof buf, &e, &used) == EV_CORRUPT && used == 0);
    buf[1] = 200; /* unknown type: skippable */
    buf[2] = 3;
    CHECK(decode_exact(buf, sizeof buf, &e, &used) == EV_UNKNOWN && used == EV_HEADER_SIZE + 3);

    /* None of the failures above may touch *out. Comparing bytes is valid here
     * because "before" is a byte copy and nothing should have stored to e. */
    CHECK(memcmp(&e, &before, sizeof e) == 0);
}

static void test_encode_limits(void)
{
    struct event e = {.type = EV_NOTE, .as.note = {.len = EV_NOTE_MAX}};
    uint8_t out[EV_RECORD_MAX];
    uint8_t untouched[EV_RECORD_MAX];
    memset(out, 0xAA, sizeof out);
    memset(untouched, 0xAA, sizeof untouched);

    CHECK(ev_encode(&e, out, EV_RECORD_MAX - 1) == 0);
    e.as.note.len = EV_NOTE_MAX + 1;
    CHECK(ev_encode(&e, out, sizeof out) == 0);
    e.type = 77;
    CHECK(ev_encode(&e, out, sizeof out) == 0);
    CHECK(memcmp(out, untouched, sizeof out) == 0);
    e.type = EV_NOTE;
    e.as.note.len = EV_NOTE_MAX;
    CHECK(ev_encode(&e, out, sizeof out) == EV_RECORD_MAX);
}

static void test_scan(void)
{
    uint8_t log[128];
    size_t n = 0;
    memset(log, EV_ERASED, sizeof log);
    memcpy(log + n, BOOT, sizeof BOOT);
    n += sizeof BOOT;
    static const uint8_t FUTURE[] = {0xE7, 9, 1, 0, 0, 0, 0, 0, 0, 0x55};
    memcpy(log + n, FUTURE, sizeof FUTURE);
    n += sizeof FUTURE;
    size_t note_at = n;
    memcpy(log + n, NOTE, sizeof NOTE);

    struct ev_index_entry idx[4] = {0};
    CHECK(ev_scan(log, sizeof log, idx, 4) == 2);
    CHECK(idx[0].offset == 0 && idx[0].type == EV_BOOT && idx[0].seq == 0x0102);
    CHECK(idx[1].offset == note_at && idx[1].type == EV_NOTE && idx[1].time_ms == 16);
    CHECK(idx[0].has_payload && idx[1].has_payload);
    CHECK(ev_scan(log, sizeof log, idx, 1) == 1);
    log[note_at] = 0x00; /* damage the second known record */
    CHECK(ev_scan(log, sizeof log, idx, 4) == 1);
}

int main(void)
{
    CHECK(sizeof(struct ev_index_entry) <= 12);
    test_vectors();
    test_rejects();
    test_encode_limits();
    test_scan();
    printf("evlog_test: %s (%d failed checks)\n", failures ? "FAILED" : "PASSED", failures);
    return failures != 0;
}
