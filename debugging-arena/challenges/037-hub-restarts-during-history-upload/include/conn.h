/**
 * @file conn.h
 * @brief One sensor connection of the hub: stream reassembly and per-sensor bookkeeping.
 *
 * The hub runs one worker thread per connected sensor. The worker reads bytes from the
 * socket and passes them to conn_feed(), which cuts the byte stream into frames, decodes
 * them (frame.h) and updates the statistics below. Everything in a conn_t is owned by that
 * one worker; nothing here is shared between threads.
 */
#ifndef HUB_CONN_H
#define HUB_CONN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** Stack size of a connection worker. The hub serves several hundred sensors from a small
 *  box; this is what the memory budget leaves for each of them. */
#define CONN_WORKER_STACK_BYTES (64u * 1024u)

typedef struct {
    uint32_t frames_ok;        /**< frames decoded and handled */
    uint32_t frames_bad;       /**< frames dropped (any reason) */
    uint32_t readings;         /**< FRAME_READING count */
    uint16_t sensor_id;        /**< from the last reading */
    int16_t  last_temp_c10;    /**< temperature of the last reading, 0.1 degC */
    uint16_t last_hum_c10;     /**< humidity of the last reading, 0.1 % */
    uint16_t last_batt_mv;     /**< battery of the last reading, mV */
    uint32_t status_reports;   /**< FRAME_STATUS count */
    uint32_t uptime_s;         /**< from the last status report */
    uint32_t pings;            /**< FRAME_PING count */
    uint32_t history_chunks;   /**< FRAME_HISTORY count */
    uint64_t history_bytes;    /**< total payload bytes of all history chunks */
    uint32_t history_fnv1a;    /**< FNV-1a hash over all history payload bytes, in order */
    uint8_t  last_seq;         /**< seq of the last good frame */
} conn_stats_t;

typedef struct {
    uint8_t     *rx;           /**< stuffed bytes of the frame being received */
    size_t       rx_len;
    size_t       rx_cap;
    bool         in_frame;     /**< an opening flag has been seen */
    bool         oversized;    /**< current frame exceeded FRAME_MAX_RAW; drop it at the flag */
    conn_stats_t stats;
} conn_t;

/** Prepare a connection. @return 0 on success, -1 when memory is exhausted. */
int conn_init(conn_t *c);

/** Release everything conn_init() and conn_feed() allocated. */
void conn_free(conn_t *c);

/**
 * Consume @p n bytes that arrived from the sensor. May be called with any split of the
 * stream, down to one byte at a time. Invalid frames are counted in stats.frames_bad and
 * skipped; the stream stays usable.
 */
void conn_feed(conn_t *c, const uint8_t *data, size_t n);

/** Statistics of this connection. */
const conn_stats_t *conn_stats(const conn_t *c);

#endif /* HUB_CONN_H */
