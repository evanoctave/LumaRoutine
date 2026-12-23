/* Tests for the gateway core. Do not edit: `make test` must pass with this file as it is.
 * Only the public interface in gateway.h is used. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gateway.h"
#include "mem.h"

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);               \
            exit(1);                                                                 \
        }                                                                            \
    } while (0)

#define RUN(t)                                                                       \
    do {                                                                             \
        printf("[ RUN ] %s\n", #t);                                                  \
        fflush(stdout);                                                              \
        t();                                                                         \
        CHECK(mem_live() == 0);                                                      \
        printf("[  OK ] %s\n", #t);                                                  \
    } while (0)

#define MAX_SEQ 4000u

typedef struct {
    int link_up;
    uint32_t awaiting;
    unsigned char delivered[MAX_SEQ];
} modem_t;

typedef struct {
    uint32_t next;              /* sequence number expected next */
    unsigned long count;
} reader_t;

static void modem_send(void *ctx, const msg_t *m)
{
    modem_t *md = ctx;
    CHECK(m->seq > 0 && m->seq < MAX_SEQ);
    md->awaiting = md->link_up ? m->seq : 0;
}

/* The payload of message #seq is derived from seq, so a record can be checked on its own. */
static void check_record(const msg_t *m)
{
    char want[24];
    int n = snprintf(want, sizeof want, "sample-%u", (unsigned)m->seq);
    CHECK(m->len == (size_t)n);
    CHECK(memcmp(m->payload, want, (size_t)n) == 0);
    CHECK(m->node == m->seq % 5u);
}

static void historian_write(void *ctx, const msg_t *m)
{
    reader_t *r = ctx;
    check_record(m);
    CHECK(m->seq == r->next);   /* complete and in order */
    r->next++;
    r->count++;
}

static void panel_show(void *ctx, const msg_t *m)
{
    reader_t *r = ctx;
    check_record(m);
    CHECK(m->kind == MSG_ALARM);
    CHECK(m->seq >= r->next);
    r->next = m->seq + 1;
    r->count++;
}

typedef struct {
    gateway_t *gw;
    modem_t modem;
    uint32_t now;
    uint32_t seq;
} rig_t;

static void rig_open(rig_t *r, size_t up, size_t hist, size_t alarms)
{
    memset(r, 0, sizeof *r);
    r->modem.link_up = 1;
    gw_config_t cfg = {.uplink_backlog = up, .historian_backlog = hist, .alarm_backlog = alarms,
                       .send = modem_send, .send_ctx = &r->modem};
    r->gw = gw_create(&cfg);
    CHECK(r->gw != NULL);
}

/* One step of `dt` ms: acknowledge, optionally ingest, run the uplink. */
static void step(rig_t *r, uint32_t dt, int ingest, msg_kind_t kind)
{
    r->now += dt;
    if (r->modem.awaiting != 0) {
        uint32_t seq = r->modem.awaiting;
        r->modem.awaiting = 0;
        CHECK(!r->modem.delivered[seq]);
        r->modem.delivered[seq] = 1;
        gw_ack(r->gw, seq);
    }
    if (ingest) {
        char text[24];
        r->seq++;
        int n = snprintf(text, sizeof text, "sample-%u", (unsigned)r->seq);
        CHECK(gw_ingest(r->gw, r->now, (uint16_t)(r->seq % 5u), kind, text, (size_t)n));
    }
    gw_tick(r->gw, r->now);
}

static void check_accounting(const rig_t *r)
{
    gw_stats_t s = gw_stats(r->gw);
    CHECK(s.ingested == r->seq);
    CHECK(s.uplink_delivered + s.uplink_dropped + s.uplink_pending == s.ingested);
}

static void test_healthy_link_delivers_everything(void)
{
    rig_t r;
    rig_open(&r, 8, 64, 4);
    reader_t hist = {1, 0};
    for (int i = 0; i < 200; i++) {
        step(&r, 500, 1, MSG_SAMPLE);
        if (i % 50 == 49) {
            gw_flush_historian(r.gw, historian_write, &hist);
        }
    }
    step(&r, 500, 0, MSG_SAMPLE);
    check_accounting(&r);
    CHECK(hist.count == 200);
    CHECK(gw_stats(r.gw).uplink_delivered == 200);
    CHECK(gw_stats(r.gw).uplink_dropped == 0);
    gw_destroy(r.gw);
}

static void test_short_outage_retries_without_loss(void)
{
    rig_t r;
    rig_open(&r, 32, 64, 4);
    reader_t hist = {1, 0};
    r.modem.link_up = 0;
    for (int i = 0; i < 20; i++) {
        step(&r, 500, 1, MSG_SAMPLE);
    }
    r.modem.link_up = 1;
    for (int i = 0; i < 80; i++) {
        step(&r, 500, 0, MSG_SAMPLE);
    }
    check_accounting(&r);
    CHECK(gw_stats(r.gw).uplink_delivered == 20);
    CHECK(gw_flush_historian(r.gw, historian_write, &hist) == 20);
    gw_destroy(r.gw);
}

/* The outage lasts long enough for new data to fill the uplink backlog. */
static void long_outage(size_t backlog, int flush_every)
{
    rig_t r;
    rig_open(&r, backlog, 128, 4);
    reader_t hist = {1, 0};
    r.modem.link_up = 0;
    for (int i = 1; i <= 100; i++) {
        step(&r, 500, 1, MSG_SAMPLE);
        check_accounting(&r);
        if (i % flush_every == 0) {
            gw_flush_historian(r.gw, historian_write, &hist);
        }
    }
    gw_flush_historian(r.gw, historian_write, &hist);
    CHECK(hist.count == 100);
    CHECK(gw_stats(r.gw).uplink_timeouts > 0);

    r.modem.link_up = 1;
    for (int i = 0; i < 200; i++) {
        step(&r, 500, 0, MSG_SAMPLE);
    }
    check_accounting(&r);
    CHECK(gw_stats(r.gw).uplink_pending == 0);
    CHECK(r.modem.delivered[100]);      /* the newest data survives an outage */
    gw_destroy(r.gw);
}

static void test_long_outage_historian_slower_than_retry(void)
{
    long_outage(16, 60);
}

static void test_long_outage_historian_faster_than_retry(void)
{
    long_outage(4, 3);
}

static void test_alarms_survive_an_outage(void)
{
    rig_t r;
    rig_open(&r, 4, 128, 64);
    reader_t hist = {1, 0};
    reader_t panel = {1, 0};
    r.modem.link_up = 0;
    for (int i = 0; i < 60; i++) {
        step(&r, 500, 1, MSG_ALARM);
    }
    CHECK(gw_drain_alarms(r.gw, panel_show, &panel) == 60);
    CHECK(gw_flush_historian(r.gw, historian_write, &hist) == 60);
    check_accounting(&r);
    gw_destroy(r.gw);
}

static void test_flapping_link_and_shutdown_with_data_queued(void)
{
    rig_t r;
    rig_open(&r, 6, 32, 8);
    reader_t hist = {1, 0};
    reader_t panel = {1, 0};
    for (int i = 1; i <= 1500; i++) {
        r.modem.link_up = (i / 37) % 3 == 0;
        step(&r, 700, i % 4 != 0, i % 11 == 0 ? MSG_ALARM : MSG_SAMPLE);
        if (i % 29 == 0) {
            gw_flush_historian(r.gw, historian_write, &hist);
        }
        if (i % 13 == 0) {
            gw_drain_alarms(r.gw, panel_show, &panel);
        }
        check_accounting(&r);
    }
    gw_destroy(r.gw);           /* must release what is still queued, exactly once */
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    RUN(test_healthy_link_delivers_everything);
    RUN(test_short_outage_retries_without_loss);
    RUN(test_long_outage_historian_slower_than_retry);
    RUN(test_long_outage_historian_faster_than_retry);
    RUN(test_alarms_survive_an_outage);
    RUN(test_flapping_link_and_shutdown_with_data_queued);
    puts("all tests passed");
    return 0;
}
