/* Reference solution for the tb-1-05 lab. */
#include <evlog.h>
#include <string.h>

enum { OFF_MARKER = 0, OFF_TYPE = 1, OFF_LEN = 2, OFF_SEQ = 3, OFF_TIME = 5 };
_Static_assert(OFF_TIME + 4 == EV_HEADER_SIZE, "header layout");

#define BOOT_SIZE 5u
#define ALARM_SIZE 5u

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)v);
    put16(p + 2, (uint16_t)(v >> 16));
}

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)((unsigned)p[0] | ((unsigned)p[1] << 8));
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)get16(p) | ((uint32_t)get16(p + 2) << 16);
}

static int16_t get_s16(const uint8_t *p)
{
    uint16_t u = get16(p);
    return (u <= INT16_MAX) ? (int16_t)u : (int16_t)((int32_t)u - 65536);
}

/* Is len a possible payload length for this (known) type? */
static bool len_ok(uint8_t type, size_t len)
{
    switch (type) {
    case EV_BOOT:
        return len == BOOT_SIZE;
    case EV_TEMP_ALARM:
        return len == ALARM_SIZE;
    case EV_NOTE:
        return len <= EV_NOTE_MAX;
    default:
        return false;
    }
}

size_t ev_encode(const struct event *e, uint8_t *out, size_t cap)
{
    size_t len;
    switch (e->type) {
    case EV_BOOT:
        len = BOOT_SIZE;
        break;
    case EV_TEMP_ALARM:
        len = ALARM_SIZE;
        break;
    case EV_NOTE:
        len = e->as.note.len;
        break;
    default:
        return 0;
    }
    if (!len_ok(e->type, len) || cap < EV_HEADER_SIZE + len) {
        return 0;
    }

    out[OFF_MARKER] = EV_MARKER;
    out[OFF_TYPE] = e->type;
    out[OFF_LEN] = (uint8_t)len;
    put16(out + OFF_SEQ, e->seq);
    put32(out + OFF_TIME, e->time_ms);

    uint8_t *p = out + EV_HEADER_SIZE;
    if (e->type == EV_BOOT) {
        p[0] = e->as.boot.reset_cause;
        put32(p + 1, e->as.boot.boot_count);
    } else if (e->type == EV_TEMP_ALARM) {
        p[0] = e->as.alarm.sensor;
        put16(p + 1, (uint16_t)e->as.alarm.temp_deci_c);
        put16(p + 3, (uint16_t)e->as.alarm.limit_deci_c);
    } else {
        memcpy(p, e->as.note.text, len);
    }
    return EV_HEADER_SIZE + len;
}

enum ev_status ev_decode(const uint8_t *in, size_t len, struct event *out, size_t *used)
{
    *used = 0;
    if (len == 0 || in[OFF_MARKER] == EV_ERASED) {
        return EV_END;
    }
    if (in[OFF_MARKER] != EV_MARKER) {
        return EV_CORRUPT;
    }
    if (len < EV_HEADER_SIZE) {
        return EV_TRUNCATED;
    }
    uint8_t type = in[OFF_TYPE];
    size_t n = in[OFF_LEN];
    bool known = type == EV_BOOT || type == EV_TEMP_ALARM || type == EV_NOTE;
    if (known && !len_ok(type, n)) {
        return EV_CORRUPT;
    }
    if (len - EV_HEADER_SIZE < n) {
        return EV_TRUNCATED;
    }
    if (!known) {
        *used = EV_HEADER_SIZE + n;
        return EV_UNKNOWN;
    }

    struct event e = {.type = type, .seq = get16(in + OFF_SEQ), .time_ms = get32(in + OFF_TIME)};
    const uint8_t *p = in + EV_HEADER_SIZE;
    if (type == EV_BOOT) {
        e.as.boot.reset_cause = p[0];
        e.as.boot.boot_count = get32(p + 1);
    } else if (type == EV_TEMP_ALARM) {
        e.as.alarm.sensor = p[0];
        e.as.alarm.temp_deci_c = get_s16(p + 1);
        e.as.alarm.limit_deci_c = get_s16(p + 3);
    } else {
        e.as.note.len = (uint8_t)n;
        memcpy(e.as.note.text, p, n);
    }
    *out = e;
    *used = EV_HEADER_SIZE + n;
    return EV_OK;
}

size_t ev_scan(const uint8_t *log, size_t len, struct ev_index_entry *idx, size_t max)
{
    size_t pos = 0;
    size_t count = 0;
    while (count < max) {
        struct event e;
        size_t used;
        enum ev_status st = ev_decode(log + pos, len - pos, &e, &used);
        if (st == EV_OK) {
            idx[count++] = (struct ev_index_entry){
                .offset = (uint32_t)pos,
                .time_ms = e.time_ms,
                .seq = e.seq,
                .type = e.type,
                .has_payload = used > EV_HEADER_SIZE,
            };
        } else if (st != EV_UNKNOWN) {
            break;
        }
        pos += used; /* used >= EV_HEADER_SIZE and <= len - pos */
    }
    return count;
}
