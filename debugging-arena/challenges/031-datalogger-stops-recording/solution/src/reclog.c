/* Record log: packs records from several sampler threads into blocks for the storage sink.
 * See include/reclog.h for the record layout and the API contract.
 */
#include "reclog.h"

#include <string.h>

/* 8-bit check value: inverted sum of every byte of the record except the check byte. */
static uint8_t record_check(const uint8_t *rec, size_t total_len)
{
    unsigned sum = 0u;
    for (size_t i = 0; i < total_len; i++) {
        if (i != 3u) {
            sum += rec[i];
        }
    }
    return (uint8_t)~sum;
}

static void put_le32(uint8_t *dst, uint32_t v)
{
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
    dst[2] = (uint8_t)((v >> 16) & 0xFFu);
    dst[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t get_le32(const uint8_t *src)
{
    return (uint32_t)src[0] | ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

/* Hand the current block to the sink. Caller holds log->lock.
 * On failure the block stays as it is so the next attempt writes the same bytes. */
static int flush_locked(reclog_t *log)
{
    if (log->used == 0u) {
        return RECLOG_OK;
    }
    if (log->sink(log->sink_ctx, log->block, log->used) != 0) {
        log->stats.sink_errors++;
        return RECLOG_E_IO;
    }
    log->stats.blocks_written++;
    log->stats.records_written += log->records_in_block;
    log->used = 0u;
    log->records_in_block = 0u;
    return RECLOG_OK;
}

int reclog_init(reclog_t *log, reclog_sink_fn sink, void *sink_ctx)
{
    if (log == NULL || sink == NULL) {
        return RECLOG_E_ARG;
    }
    memset(log, 0, sizeof *log);
    if (pthread_mutex_init(&log->lock, NULL) != 0) {
        return RECLOG_E_ARG;
    }
    log->sink = sink;
    log->sink_ctx = sink_ctx;
    return RECLOG_OK;
}

int reclog_append(reclog_t *log, uint8_t sensor, uint32_t ts_ms,
                  const void *payload, size_t len)
{
    if (log == NULL || (payload == NULL && len != 0u)) {
        return RECLOG_E_ARG;
    }
    if (len > RECLOG_MAX_PAYLOAD) {
        return RECLOG_E_TOO_BIG;
    }
    const size_t total = RECLOG_HEADER_SIZE + len;

    pthread_mutex_lock(&log->lock);

    if (log->closed) {
        pthread_mutex_unlock(&log->lock);
        return RECLOG_E_CLOSED;
    }

    if (log->used + total > RECLOG_BLOCK_SIZE) {
        /* No room: the block has to go to storage before this record can be taken. */
        const int rc = flush_locked(log);
        if (rc != RECLOG_OK) {
            log->stats.dropped++;
            pthread_mutex_unlock(&log->lock);
            return rc;
        }
    }

    uint8_t *rec = &log->block[log->used];
    rec[0] = RECLOG_MAGIC;
    rec[1] = sensor;
    rec[2] = (uint8_t)len;
    rec[3] = 0u;
    put_le32(&rec[4], ts_ms);
    if (len != 0u) {
        memcpy(&rec[RECLOG_HEADER_SIZE], payload, len);
    }
    rec[3] = record_check(rec, total);

    log->used += total;
    log->records_in_block++;
    log->stats.appended++;

    pthread_mutex_unlock(&log->lock);
    return RECLOG_OK;
}

int reclog_flush(reclog_t *log)
{
    if (log == NULL) {
        return RECLOG_E_ARG;
    }
    pthread_mutex_lock(&log->lock);
    const int rc = flush_locked(log);
    pthread_mutex_unlock(&log->lock);
    return rc;
}

void reclog_get_stats(reclog_t *log, reclog_stats_t *out)
{
    if (log == NULL || out == NULL) {
        return;
    }
    pthread_mutex_lock(&log->lock);
    *out = log->stats;
    pthread_mutex_unlock(&log->lock);
}

int reclog_close(reclog_t *log)
{
    if (log == NULL) {
        return RECLOG_E_ARG;
    }
    pthread_mutex_lock(&log->lock);
    const int rc = flush_locked(log);
    log->closed = 1;
    pthread_mutex_unlock(&log->lock);
    return rc;
}

void reclog_destroy(reclog_t *log)
{
    if (log != NULL) {
        pthread_mutex_destroy(&log->lock);
    }
}

int reclog_next_record(const uint8_t *block, size_t block_len, size_t *offset,
                       uint8_t *sensor, uint32_t *ts_ms,
                       const uint8_t **payload, size_t *len)
{
    if (block == NULL || offset == NULL) {
        return -1;
    }
    if (*offset == block_len) {
        return 0;
    }
    if (*offset > block_len || block_len - *offset < RECLOG_HEADER_SIZE) {
        return -1;
    }
    const uint8_t *rec = &block[*offset];
    const size_t   plen = rec[2];
    const size_t   total = RECLOG_HEADER_SIZE + plen;

    if (rec[0] != RECLOG_MAGIC || plen > RECLOG_MAX_PAYLOAD || block_len - *offset < total) {
        return -1;
    }
    if (record_check(rec, total) != rec[3]) {
        return -1;
    }
    if (sensor != NULL) {
        *sensor = rec[1];
    }
    if (ts_ms != NULL) {
        *ts_ms = get_le32(&rec[4]);
    }
    if (payload != NULL) {
        *payload = &rec[RECLOG_HEADER_SIZE];
    }
    if (len != NULL) {
        *len = plen;
    }
    *offset += total;
    return 1;
}
