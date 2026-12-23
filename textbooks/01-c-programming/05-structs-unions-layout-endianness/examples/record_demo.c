#include <stdio.h>

#include "record.h"

static void dump(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        printf("%02x%c", (unsigned)p[i], i + 1 == n ? '\n' : ' ');
    }
}

int main(void)
{
    const struct reading in[2] = {
        {.sensor_id = 0x1234, .flags = 0x81, .temp_centi_c = -200, .uptime_ms = 0x01020304u},
        {.sensor_id = 7, .temp_centi_c = 2345, .uptime_ms = 86400000u,
         .has_humidity = true, .humidity_centi_pct = 4500},
    };
    uint8_t log[64];
    size_t end = 0;
    for (size_t i = 0; i < 2; i++) {
        end += record_encode(&in[i], log + end, sizeof log - end);
    }
    printf("log (%zu bytes): ", end);
    dump(log, end);

    for (size_t pos = 0; pos < end;) {
        struct reading r;
        size_t used;
        enum rec_status st = record_decode(log + pos, end - pos, &r, &used);
        if (st != REC_OK) {
            printf("offset %zu: error %d\n", pos, (int)st);
            return 1;
        }
        printf("offset %2zu: sensor %u flags 0x%02x temp %d uptime %u", pos,
               (unsigned)r.sensor_id, (unsigned)r.flags, r.temp_centi_c, (unsigned)r.uptime_ms);
        if (r.has_humidity) {
            printf(" rh %u", (unsigned)r.humidity_centi_pct);
        }
        printf("\n");
        pos += used;
    }
    return 0;
}
