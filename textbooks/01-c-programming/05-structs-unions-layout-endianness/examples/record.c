#include "record.h"

#include "wire.h"

size_t record_encode(const struct reading *r, uint8_t *out, size_t cap)
{
    size_t size = r->has_humidity ? REC_V2_SIZE : REC_V1_SIZE;
    if (cap < size) {
        return 0;
    }
    out[REC_OFF_MAGIC] = RECORD_MAGIC;
    out[REC_OFF_VERSION] = r->has_humidity ? 2u : 1u;
    out[REC_OFF_LENGTH] = (uint8_t)size;
    put_be16(out + REC_OFF_SENSOR, r->sensor_id);
    out[REC_OFF_FLAGS] = r->flags;
    put_be16(out + REC_OFF_TEMP, (uint16_t)r->temp_centi_c);
    put_be32(out + REC_OFF_UPTIME, r->uptime_ms);
    if (r->has_humidity) {
        put_be16(out + REC_OFF_HUMIDITY, r->humidity_centi_pct);
    }
    return size;
}

enum rec_status record_decode(const uint8_t *in, size_t len, struct reading *out, size_t *used)
{
    /* Order matters: never read a byte before knowing that it exists. */
    if (len <= REC_OFF_LENGTH) {
        return REC_TRUNCATED;
    }
    if (in[REC_OFF_MAGIC] != RECORD_MAGIC) {
        return REC_BAD_MAGIC;
    }
    uint8_t version = in[REC_OFF_VERSION];
    size_t size = in[REC_OFF_LENGTH];
    if (version == 0) {
        return REC_BAD_VERSION;
    }
    /* Known versions have an exact size; newer ones must be at least v2. */
    if ((version == 1 && size != REC_V1_SIZE) || (version == 2 && size != REC_V2_SIZE) ||
        (version > 2 && size < REC_V2_SIZE)) {
        return REC_BAD_LENGTH;
    }
    if (len < size) {
        return REC_TRUNCATED;
    }

    struct reading r = {
        .sensor_id = get_be16(in + REC_OFF_SENSOR),
        .flags = in[REC_OFF_FLAGS],
        .temp_centi_c = to_i16(get_be16(in + REC_OFF_TEMP)),
        .uptime_ms = get_be32(in + REC_OFF_UPTIME),
        .has_humidity = version >= 2,
    };
    if (r.has_humidity) {
        r.humidity_centi_pct = get_be16(in + REC_OFF_HUMIDITY);
    }
    *out = r;
    *used = size;
    return REC_OK;
}
