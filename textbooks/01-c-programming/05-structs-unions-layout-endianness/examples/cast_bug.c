/* DELIBERATELY WRONG decoders (defined behaviour, wrong answers): overlaying a
 * struct on wire bytes. memcpy is used so that the only faults left are layout
 * and byte order. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "record.h"

struct wire_natural {
    uint8_t magic, version, length;
    uint16_t sensor_id;
    uint8_t flags;
    int16_t temp;
    uint32_t uptime_ms;
};

struct __attribute__((packed)) wire_packed {
    uint8_t magic, version, length;
    uint16_t sensor_id;
    uint8_t flags;
    int16_t temp;
    uint32_t uptime_ms;
};

#define SHOW(name, w)                                                             \
    printf("%-8s size %2zu: sensor 0x%04x flags 0x%02x temp %6d uptime 0x%08x\n", \
           name, sizeof(w), (unsigned)(w).sensor_id, (unsigned)(w).flags,         \
           (int)(w).temp, (unsigned)(w).uptime_ms)

int main(void)
{
    const struct reading truth = {.sensor_id = 0x1234, .flags = 0x81,
                                  .temp_centi_c = -200, .uptime_ms = 0x01020304u};
    uint8_t buf[32] = {0}; /* larger than either struct, so memcpy stays in bounds */
    record_encode(&truth, buf, sizeof buf);

    struct wire_natural n;
    struct wire_packed p;
    memcpy(&n, buf, sizeof n);
    memcpy(&p, buf, sizeof p);

    printf("%-16s: sensor 0x1234 flags 0x81 temp   -200 uptime 0x01020304\n", "expected");
    SHOW("natural", n);
    SHOW("packed", p);
    return 0;
}
