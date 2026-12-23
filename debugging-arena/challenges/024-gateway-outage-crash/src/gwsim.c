/* Bench simulation: four field nodes report twice a second in total, the historian writes
 * every 30 s, and the cellular link is lost after 40 s and comes back at 130 s. */
#include <stdio.h>
#include <string.h>

#include "gateway.h"

#define OUTAGE_FROM_MS 40000u
#define OUTAGE_TO_MS  130000u

typedef struct {
    uint32_t awaiting;          /* sequence number to acknowledge on the next step, 0 = none */
    uint32_t now_ms;
} modem_t;

typedef struct {
    unsigned long records;
    unsigned long bytes;
    uint32_t last_seq;
} disk_t;

static void modem_send(void *ctx, const msg_t *m)
{
    modem_t *modem = ctx;
    if (modem->now_ms < OUTAGE_FROM_MS || modem->now_ms >= OUTAGE_TO_MS) {
        modem->awaiting = m->seq;
    }
}

static void write_record(void *ctx, const msg_t *m)
{
    disk_t *disk = ctx;
    disk->records++;
    disk->bytes += m->len;
    disk->last_seq = m->seq;
}

int main(void)
{
    modem_t modem = {0, 0};
    disk_t disk = {0, 0, 0};
    gw_config_t cfg = {.uplink_backlog = 16, .historian_backlog = 128, .alarm_backlog = 8,
                       .send = modem_send, .send_ctx = &modem};
    gateway_t *gw = gw_create(&cfg);
    if (gw == NULL) {
        return 1;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);

    for (uint32_t now = 0; now <= 180000u; now += 500u) {
        modem.now_ms = now;
        if (modem.awaiting != 0) {
            gw_ack(gw, modem.awaiting);
            modem.awaiting = 0;
        }
        char text[24];
        unsigned node = 1u + (now / 500u) % 4u;
        int n = snprintf(text, sizeof text, "n%u T=%u.%u", node, 20u + node, (now / 500u) % 10u);
        gw_ingest(gw, now, (uint16_t)node, MSG_SAMPLE, text, (size_t)n);
        gw_tick(gw, now);

        if (now == OUTAGE_FROM_MS) {
            printf("t=%3u s  cellular link lost\n", now / 1000u);
        }
        if (now == OUTAGE_TO_MS) {
            printf("t=%3u s  cellular link restored\n", now / 1000u);
        }
        if (now != 0 && now % 30000u == 0) {
            gw_stats_t s = gw_stats(gw);
            printf("t=%3u s  historian flush: %zu records pending\n", now / 1000u,
                   s.historian_pending);
            gw_flush_historian(gw, write_record, &disk);
            printf("         written: %lu total, last #%u | uplink delivered %lu, pending %zu,"
                   " dropped %lu, timeouts %lu\n", disk.records, (unsigned)disk.last_seq,
                   s.uplink_delivered, s.uplink_pending, s.uplink_dropped, s.uplink_timeouts);
        }
    }
    gw_destroy(gw);
    puts("simulation finished");
    return 0;
}
