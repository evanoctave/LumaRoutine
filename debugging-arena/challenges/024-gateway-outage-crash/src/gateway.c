#include "gateway.h"

#include "mem.h"

struct gateway {
    uplink_t uplink;
    msgq_t historian;
    msgq_t alarms;
    uint32_t next_seq;
    unsigned long ingested;
};

gateway_t *gw_create(const gw_config_t *cfg)
{
    if (cfg == NULL || cfg->send == NULL) {
        return NULL;
    }
    gateway_t *gw = mem_calloc(1, sizeof *gw);
    if (gw == NULL) {
        return NULL;
    }
    uplink_init(&gw->uplink, cfg->uplink_backlog, cfg->send, cfg->send_ctx);
    msgq_init(&gw->historian, cfg->historian_backlog);
    msgq_init(&gw->alarms, cfg->alarm_backlog);
    gw->next_seq = 1;
    return gw;
}

void gw_destroy(gateway_t *gw)
{
    if (gw == NULL) {
        return;
    }
    uplink_close(&gw->uplink);
    msgq_clear(&gw->historian);
    msgq_clear(&gw->alarms);
    mem_free(gw);
}

bool gw_ingest(gateway_t *gw, uint32_t now_ms, uint16_t node, msg_kind_t kind,
               const void *payload, size_t len)
{
    msg_t *m = msg_new(gw->next_seq, now_ms, node, kind, payload, len);
    if (m == NULL) {
        return false;
    }
    gw->next_seq++;
    gw->ingested++;

    msgq_push(&gw->historian, m);
    uplink_submit(&gw->uplink, m);
    if (kind == MSG_ALARM) {
        msgq_push(&gw->alarms, m);
    }
    msg_unref(m);               /* the consumers hold their own references */
    return true;
}

void gw_tick(gateway_t *gw, uint32_t now_ms)
{
    uplink_tick(&gw->uplink, now_ms);
}

void gw_ack(gateway_t *gw, uint32_t seq)
{
    uplink_ack(&gw->uplink, seq);
}

static size_t drain(msgq_t *q, gw_record_fn fn, void *ctx)
{
    size_t n = 0;
    msg_t *m;
    while ((m = msgq_pop(q)) != NULL) {
        fn(ctx, m);
        msg_unref(m);
        n++;
    }
    return n;
}

size_t gw_flush_historian(gateway_t *gw, gw_record_fn write, void *ctx)
{
    return drain(&gw->historian, write, ctx);
}

size_t gw_drain_alarms(gateway_t *gw, gw_record_fn show, void *ctx)
{
    return drain(&gw->alarms, show, ctx);
}

gw_stats_t gw_stats(const gateway_t *gw)
{
    gw_stats_t s = {
        .ingested = gw->ingested,
        .uplink_delivered = gw->uplink.delivered,
        .uplink_dropped = gw->uplink.backlog.dropped,
        .uplink_timeouts = gw->uplink.timeouts,
        .uplink_pending = gw->uplink.backlog.count + (gw->uplink.inflight != NULL ? 1u : 0u),
        .historian_pending = gw->historian.count,
        .alarm_pending = gw->alarms.count,
    };
    return s;
}
