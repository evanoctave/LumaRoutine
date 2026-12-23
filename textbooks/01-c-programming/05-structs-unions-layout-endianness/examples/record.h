/** Sensor record codec.
 *
 * Wire format, all multi-byte fields big-endian:
 *
 *   offset size field
 *        0    1 magic (0x5E)
 *        1    1 version (1, 2, ...; newer versions only append fields)
 *        2    1 length: total bytes of this record, header included
 *        3    2 sensor_id
 *        5    1 flags
 *        6    2 temperature, signed, hundredths of a degree Celsius
 *        8    4 uptime_ms
 *       12    2 relative humidity, hundredths of a percent   (version >= 2)
 */
#ifndef RECORD_H
#define RECORD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RECORD_MAGIC 0x5Eu

enum {
    REC_OFF_MAGIC = 0,
    REC_OFF_VERSION = 1,
    REC_OFF_LENGTH = 2,
    REC_OFF_SENSOR = 3,
    REC_OFF_FLAGS = 5,
    REC_OFF_TEMP = 6,
    REC_OFF_UPTIME = 8,
    REC_V1_SIZE = 12,
    REC_OFF_HUMIDITY = 12,
    REC_V2_SIZE = 14
};

_Static_assert(REC_OFF_UPTIME + 4 == REC_V1_SIZE, "v1 layout");
_Static_assert(REC_OFF_HUMIDITY == REC_V1_SIZE, "v2 appends to v1");
_Static_assert(REC_OFF_HUMIDITY + 2 == REC_V2_SIZE, "v2 layout");

/** In-memory form. Its layout is the compiler's business; it never hits the wire. */
struct reading {
    uint32_t uptime_ms;
    uint16_t sensor_id;
    int16_t temp_centi_c;
    uint16_t humidity_centi_pct; /* meaningful only if has_humidity */
    uint8_t flags;
    bool has_humidity;
};

enum rec_status { REC_OK, REC_TRUNCATED, REC_BAD_MAGIC, REC_BAD_VERSION, REC_BAD_LENGTH };

/** Encode r as v2 if it has humidity, else v1. Returns bytes written, 0 if cap is too small. */
size_t record_encode(const struct reading *r, uint8_t *out, size_t cap);

/** Decode the record at the start of in[0..len). On REC_OK fills *out and sets
 *  *used to the record's length; otherwise leaves both untouched. */
enum rec_status record_decode(const uint8_t *in, size_t len, struct reading *out, size_t *used);

#endif
