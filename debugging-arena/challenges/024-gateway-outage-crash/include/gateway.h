/**
 * @file gateway.h
 * @brief Telemetry gateway core: field samples in; cellular uplink, local historian and alarm
 *        panel out. Single-threaded; time is passed in by the caller.
 */
#ifndef GW_GATEWAY_H
#define GW_GATEWAY_H

#include <stdbool.h>

#include "uplink.h"

typedef struct gateway gateway_t;

typedef struct {
    size_t uplink_backlog;      /**< messages kept for the uplink */
    size_t historian_backlog;   /**< messages buffered between historian flushes */
    size_t alarm_backlog;       /**< unacknowledged alarms kept for the panel */
    uplink_send_fn send;        /**< radio modem driver */
    void *send_ctx;
} gw_config_t;

/**
 * Invariant: every ingested message is eventually delivered by the uplink, still waiting for
 * it, or counted in uplink_dropped.
 */
typedef struct {
    unsigned long ingested;
    unsigned long uplink_delivered;
    unsigned long uplink_dropped;
    unsigned long uplink_timeouts;
    size_t uplink_pending;      /**< backlog plus the message in flight */
    size_t historian_pending;
    size_t alarm_pending;
} gw_stats_t;

/** Consumer of one record; the message is only valid for the duration of the call. */
typedef void (*gw_record_fn)(void *ctx, const msg_t *m);

gateway_t *gw_create(const gw_config_t *cfg);
void gw_destroy(gateway_t *gw);

/** A frame arrived from a field node. @return false if it was rejected. */
bool gw_ingest(gateway_t *gw, uint32_t now_ms, uint16_t node, msg_kind_t kind,
               const void *payload, size_t len);

void gw_tick(gateway_t *gw, uint32_t now_ms);
void gw_ack(gateway_t *gw, uint32_t seq);

/** Write out everything buffered for the historian, oldest first. @return records written. */
size_t gw_flush_historian(gateway_t *gw, gw_record_fn write, void *ctx);

/** Hand the pending alarms to the panel, oldest first. @return alarms handed over. */
size_t gw_drain_alarms(gateway_t *gw, gw_record_fn show, void *ctx);

gw_stats_t gw_stats(const gateway_t *gw);

#endif /* GW_GATEWAY_H */
