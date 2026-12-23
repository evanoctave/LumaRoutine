/* Golden byte vectors: the expected bytes are written out by hand from the
 * format table, so the test means the same thing on any host byte order. */
#include <stdio.h>
#include <string.h>

#include "record.h"

static int failures;

#define CHECK(c)                                              \
    do {                                                      \
        if (!(c)) {                                           \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            failures++;                                       \
        }                                                     \
    } while (0)

static const uint8_t V1[REC_V1_SIZE] = {0x5E, 0x01, 0x0C, 0x12, 0x34, 0x81,
                                        0xFF, 0x38, 0x01, 0x02, 0x03, 0x04};
static const uint8_t V2[REC_V2_SIZE] = {0x5E, 0x02, 0x0E, 0x00, 0x07, 0x00, 0x09,
                                        0x29, 0x80, 0x00, 0x00, 0x01, 0x11, 0x94};

int main(void)
{
    struct reading r;
    size_t used = 0;
    uint8_t out[32];

    CHECK(record_decode(V1, sizeof V1, &r, &used) == REC_OK);
    CHECK(used == REC_V1_SIZE && r.sensor_id == 0x1234 && r.flags == 0x81);
    CHECK(r.temp_centi_c == -200 && r.uptime_ms == 0x01020304u && !r.has_humidity);
    CHECK(record_encode(&r, out, sizeof out) == sizeof V1 && memcmp(out, V1, sizeof V1) == 0);

    CHECK(record_decode(V2, sizeof V2, &r, &used) == REC_OK);
    CHECK(r.sensor_id == 7 && r.temp_centi_c == 2345 && r.uptime_ms == 0x80000001u);
    CHECK(r.has_humidity && r.humidity_centi_pct == 4500);
    CHECK(record_encode(&r, out, sizeof out) == sizeof V2 && memcmp(out, V2, sizeof V2) == 0);

    /* Every proper prefix is truncated, and nothing past it is read (ASan). */
    for (size_t n = 0; n < sizeof V2; n++) {
        uint8_t exact[sizeof V2];
        uint8_t *end = exact + sizeof exact - n; /* prefix ends at the array's end */
        memcpy(end, V2, n);
        CHECK(record_decode(end, n, &r, &used) == REC_TRUNCATED);
    }

    memcpy(out, V1, sizeof V1);
    out[0] = 0x00;
    CHECK(record_decode(out, sizeof V1, &r, &used) == REC_BAD_MAGIC);
    out[0] = RECORD_MAGIC;
    out[1] = 0;
    CHECK(record_decode(out, sizeof V1, &r, &used) == REC_BAD_VERSION);
    out[1] = 1;
    out[2] = 13;
    CHECK(record_decode(out, sizeof out, &r, &used) == REC_BAD_LENGTH);

    /* A future version with extra trailing fields is still readable. */
    memcpy(out, V2, sizeof V2);
    out[1] = 3;
    out[2] = REC_V2_SIZE + 4;
    CHECK(record_decode(out, REC_V2_SIZE + 4, &r, &used) == REC_OK);
    CHECK(used == REC_V2_SIZE + 4 && r.humidity_centi_pct == 4500);

    CHECK(record_encode(&r, out, REC_V2_SIZE - 1) == 0);

    printf("record_test: %s\n", failures ? "FAILED" : "all checks passed");
    return failures != 0;
}
