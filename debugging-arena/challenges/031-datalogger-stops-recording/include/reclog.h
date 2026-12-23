/**
 * @file reclog.h
 * @brief Record log for the greenhouse data logger.
 *
 * Several sampler threads append small records. Records are packed into a fixed-size block
 * in RAM; when the block cannot take the next record it is handed to a storage sink in one
 * piece (flash media like whole blocks) and the block starts again from empty.
 *
 * Record layout inside a block (all multi-byte fields little-endian):
 *
 *   offset  size  field
 *   0       1     magic   0xA5
 *   1       1     sensor  sensor id
 *   2       1     len     payload length, 0..RECLOG_MAX_PAYLOAD
 *   3       1     check   8-bit sum of every other byte of the record, inverted
 *   4       4     ts_ms   sample time in milliseconds since boot
 *   8       len   payload
 *
 * Thread safety: every function may be called from any thread at any time.
 */
#ifndef RECLOG_H
#define RECLOG_H

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#define RECLOG_BLOCK_SIZE   256u
#define RECLOG_HEADER_SIZE  8u
#define RECLOG_MAX_PAYLOAD  32u
#define RECLOG_MAGIC        0xA5u

/** Return codes. */
enum {
    RECLOG_OK        =  0,
    RECLOG_E_ARG     = -1,   /**< NULL pointer or otherwise unusable argument            */
    RECLOG_E_TOO_BIG = -2,   /**< payload longer than RECLOG_MAX_PAYLOAD                 */
    RECLOG_E_IO      = -3,   /**< the sink refused the block; the record was NOT stored  */
    RECLOG_E_CLOSED  = -4    /**< reclog_close() has been called                         */
};

/**
 * Storage sink. Receives one complete block (a whole number of records, @p len bytes).
 * @return 0 when the block is safely stored, non-zero when it could not be written.
 *         On failure the log keeps the block and offers it again later.
 */
typedef int (*reclog_sink_fn)(void *ctx, const uint8_t *block, size_t len);

/** Counters, readable at any time with reclog_get_stats(). */
typedef struct {
    uint32_t appended;        /**< records accepted (reclog_append returned RECLOG_OK)   */
    uint32_t dropped;         /**< records refused because the sink was failing          */
    uint32_t blocks_written;  /**< blocks the sink accepted                              */
    uint32_t records_written; /**< records inside those blocks                           */
    uint32_t sink_errors;     /**< times the sink refused a block                        */
} reclog_stats_t;

typedef struct {
    pthread_mutex_t lock;
    reclog_sink_fn  sink;
    void           *sink_ctx;
    uint8_t         block[RECLOG_BLOCK_SIZE];
    size_t          used;              /**< bytes of block[] in use                      */
    uint32_t        records_in_block;
    int             closed;
    reclog_stats_t  stats;
} reclog_t;

/** Prepare @p log for use. @return RECLOG_OK or RECLOG_E_ARG. */
int reclog_init(reclog_t *log, reclog_sink_fn sink, void *sink_ctx);

/**
 * Append one record.
 *
 * If the current block has no room, the block is first written to the sink. When the sink
 * refuses it, the new record is dropped (counted in stats.dropped), RECLOG_E_IO is returned
 * and the block is kept so that a later call can try the sink again.
 *
 * @return RECLOG_OK, RECLOG_E_ARG, RECLOG_E_TOO_BIG, RECLOG_E_IO or RECLOG_E_CLOSED.
 */
int reclog_append(reclog_t *log, uint8_t sensor, uint32_t ts_ms,
                  const void *payload, size_t len);

/** Write the partly filled block to the sink now. @return RECLOG_OK or RECLOG_E_IO. */
int reclog_flush(reclog_t *log);

/** Copy the counters into @p out. */
void reclog_get_stats(reclog_t *log, reclog_stats_t *out);

/** Flush what is left, then refuse further appends. @return result of the final flush. */
int reclog_close(reclog_t *log);

/** Release the resources held by @p log (call after every user thread has stopped). */
void reclog_destroy(reclog_t *log);

/**
 * Decode the record starting at @p block[*offset].
 * On success advances *offset past the record and returns 1; returns 0 at the end of the
 * block and -1 if the bytes at *offset are not a valid record.
 */
int reclog_next_record(const uint8_t *block, size_t block_len, size_t *offset,
                       uint8_t *sensor, uint32_t *ts_ms,
                       const uint8_t **payload, size_t *len);

#endif /* RECLOG_H */
