/* hubsim - plays the traffic of three sensors through one hub connection worker.
 *
 * The worker thread is created exactly like the hub creates its connection workers: with a
 * stack of CONN_WORKER_STACK_BYTES. Each simulated sensor comes back after an outage, sends
 * a reading and a status report and then uploads the measurements it stored meanwhile as
 * FRAME_HISTORY chunks.
 *
 * Usage: hubsim
 */
#include "conn.h"
#include "frame.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#define TCP_SEGMENT 1460u     /* the worker sees the stream in pieces of this size */

struct sensor {
    uint16_t id;
    int16_t  temp_c10;
    uint16_t hum_c10;
    uint16_t batt_mv;
    uint32_t uptime_s;
    size_t   backlog_bytes;   /* stored measurements to upload */
    size_t   chunk_bytes;     /* largest history chunk this firmware sends */
};

/* Firmware 3.2 uploads in 1 KiB chunks; 3.4 sends whole flash log segments. */
static const struct sensor k_sensors[] = {
    { 17, 215, 480, 3710,  86400u,   9000u,  1024u },
    { 23, 198, 512, 3655, 172800u,  40000u, 61440u },
    { 31, 224, 455, 3580, 604800u, 150000u, 61440u },
};

static void put_be16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

static void send_frame(conn_t *c, uint8_t *wire, size_t wire_cap, uint8_t type, uint8_t seq,
                       const uint8_t *payload, size_t len)
{
    size_t n = frame_encode(type, seq, payload, len, wire, wire_cap);
    for (size_t off = 0; off < n; off += TCP_SEGMENT) {
        size_t piece = (n - off < TCP_SEGMENT) ? n - off : TCP_SEGMENT;
        conn_feed(c, wire + off, piece);
    }
}

static void play_sensor(const struct sensor *s, uint8_t *wire, size_t wire_cap, uint8_t *chunk)
{
    conn_t c;
    uint8_t seq = 0;
    uint8_t small[8];
    if (conn_init(&c) != 0) {
        printf("[sensor %u] out of memory\n", (unsigned)s->id);
        return;
    }

    put_be16(small, s->id);
    put_be16(small + 2, (uint16_t)s->temp_c10);
    put_be16(small + 4, s->hum_c10);
    put_be16(small + 6, s->batt_mv);
    send_frame(&c, wire, wire_cap, FRAME_READING, seq++, small, 8);
    const conn_stats_t *st = conn_stats(&c);
    printf("[sensor %u] reading: %d.%d C, %u.%u %%RH, %u mV\n", (unsigned)st->sensor_id,
           st->last_temp_c10 / 10, st->last_temp_c10 % 10, st->last_hum_c10 / 10u,
           st->last_hum_c10 % 10u, (unsigned)st->last_batt_mv);

    put_be16(small, (uint16_t)(s->uptime_s >> 16));
    put_be16(small + 2, (uint16_t)s->uptime_s);
    small[4] = 3;
    small[5] = (s->chunk_bytes > 1024u) ? 4 : 2;
    send_frame(&c, wire, wire_cap, FRAME_STATUS, seq++, small, 6);
    printf("[sensor %u] status: up %lu s, firmware %u.%u\n", (unsigned)s->id,
           (unsigned long)st->uptime_s, (unsigned)small[4], (unsigned)small[5]);

    printf("[sensor %u] history upload: %zu bytes in chunks of up to %zu\n", (unsigned)s->id,
           s->backlog_bytes, s->chunk_bytes);
    size_t left = s->backlog_bytes;
    uint32_t x = 0x9E3779B9u ^ s->id;
    unsigned chunk_no = 0;
    while (left > 0) {
        size_t n = (left < s->chunk_bytes) ? left : s->chunk_bytes;
        for (size_t i = 0; i < n; i++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;       /* stand-in for stored samples */
            chunk[i] = (uint8_t)x;
        }
        printf("[sensor %u]   chunk %u: %zu bytes ... ", (unsigned)s->id, ++chunk_no, n);
        fflush(stdout);
        send_frame(&c, wire, wire_cap, FRAME_HISTORY, seq++, chunk, n);
        printf("archived (total %llu bytes)\n", (unsigned long long)st->history_bytes);
        left -= n;
    }
    printf("[sensor %u] done: %lu frames ok, %lu dropped\n", (unsigned)s->id,
           (unsigned long)st->frames_ok, (unsigned long)st->frames_bad);
    conn_free(&c);
}

static void *worker_main(void *arg)
{
    (void)arg;
    size_t   wire_cap = FRAME_MAX_RAW + 2u;
    uint8_t *wire = malloc(wire_cap);
    uint8_t *chunk = malloc(FRAME_MAX_PAYLOAD);
    if (wire != NULL && chunk != NULL) {
        for (size_t i = 0; i < sizeof k_sensors / sizeof k_sensors[0]; i++) {
            play_sensor(&k_sensors[i], wire, wire_cap, chunk);
        }
    }
    free(wire);
    free(chunk);
    return NULL;
}

int main(void)
{
    pthread_attr_t attr;
    pthread_t      tid;
    printf("hubsim: connection worker with a %u-byte stack\n", CONN_WORKER_STACK_BYTES);
    fflush(stdout);
    if (pthread_attr_init(&attr) != 0 ||
        pthread_attr_setstacksize(&attr, CONN_WORKER_STACK_BYTES) != 0 ||
        pthread_create(&tid, &attr, worker_main, NULL) != 0) {
        fprintf(stderr, "hubsim: cannot start the connection worker\n");
        return 2;
    }
    pthread_attr_destroy(&attr);
    pthread_join(tid, NULL);
    printf("hubsim: all sensors served\n");
    return 0;
}
