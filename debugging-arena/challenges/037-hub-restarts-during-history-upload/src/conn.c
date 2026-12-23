/* One sensor connection: cut the byte stream into frames, decode, keep statistics. */
#include "conn.h"
#include "frame.h"

#include <stdlib.h>
#include <string.h>

#define RX_INITIAL_CAP 256u
#define FNV_OFFSET     2166136261u
#define FNV_PRIME      16777619u

static uint16_t be16(const uint8_t *p) { return (uint16_t)(((uint16_t)p[0] << 8) | p[1]); }

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* Payload layouts (docs/uplink-protocol.md):
 *   READING: sensor_id u16, temp i16 (0.1 degC), hum u16 (0.1 %), batt u16 (mV)
 *   STATUS : uptime u32 (s), firmware major u8, minor u8
 *   HISTORY: opaque bytes, forwarded to the archive
 *   PING   : empty */
static void on_frame(void *ctx, uint8_t type, uint8_t seq, const uint8_t *payload, size_t len)
{
    conn_stats_t *s = ctx;
    switch (type) {
    case FRAME_READING:
        if (len != 8) {
            s->frames_bad++;
            return;
        }
        s->sensor_id = be16(payload);
        s->last_temp_c10 = (int16_t)be16(payload + 2);
        s->last_hum_c10 = be16(payload + 4);
        s->last_batt_mv = be16(payload + 6);
        s->readings++;
        break;
    case FRAME_STATUS:
        if (len != 6) {
            s->frames_bad++;
            return;
        }
        s->uptime_s = be32(payload);
        s->status_reports++;
        break;
    case FRAME_HISTORY:
        for (size_t i = 0; i < len; i++) {
            s->history_fnv1a = (s->history_fnv1a ^ payload[i]) * FNV_PRIME;
        }
        s->history_bytes += len;
        s->history_chunks++;
        break;
    case FRAME_PING:
        if (len != 0) {
            s->frames_bad++;
            return;
        }
        s->pings++;
        break;
    default:
        s->frames_bad++;
        return;
    }
    s->frames_ok++;
    s->last_seq = seq;
}

int conn_init(conn_t *c)
{
    memset(c, 0, sizeof *c);
    c->rx = malloc(RX_INITIAL_CAP);
    if (c->rx == NULL) {
        return -1;
    }
    c->rx_cap = RX_INITIAL_CAP;
    c->stats.history_fnv1a = FNV_OFFSET;
    return 0;
}

void conn_free(conn_t *c)
{
    free(c->rx);
    memset(c, 0, sizeof *c);
}

/* Append one stuffed byte to the frame being received; the buffer doubles up to
 * FRAME_MAX_RAW. A longer run of bytes cannot be a frame and is dropped as a whole. */
static void rx_append(conn_t *c, uint8_t b)
{
    if (c->oversized) {
        return;
    }
    if (c->rx_len == c->rx_cap) {
        size_t bigger = c->rx_cap * 2;
        if (bigger > FRAME_MAX_RAW) {
            bigger = FRAME_MAX_RAW;
        }
        uint8_t *p = (bigger > c->rx_cap) ? realloc(c->rx, bigger) : NULL;
        if (p == NULL) {
            c->oversized = true;
            return;
        }
        c->rx = p;
        c->rx_cap = bigger;
    }
    c->rx[c->rx_len++] = b;
}

static void end_of_frame(conn_t *c)
{
    if (c->oversized) {
        c->stats.frames_bad++;
    } else if (c->rx_len > 0) {               /* two flags in a row: idle fill, not a frame */
        if (frame_decode(c->rx, c->rx_len, on_frame, &c->stats) != FRAME_OK) {
            c->stats.frames_bad++;
        }
    }
    c->rx_len = 0;
    c->oversized = false;
}

void conn_feed(conn_t *c, const uint8_t *data, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        uint8_t b = data[i];
        if (b == FRAME_FLAG) {
            if (c->in_frame) {
                end_of_frame(c);
            }
            c->in_frame = true;               /* a flag both closes and opens */
        } else if (c->in_frame) {
            rx_append(c, b);
        }
        /* bytes before the first flag belong to a frame we did not see the start of */
    }
}

const conn_stats_t *conn_stats(const conn_t *c)
{
    return &c->stats;
}
