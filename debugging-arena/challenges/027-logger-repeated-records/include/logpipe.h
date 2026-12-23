/** @file logpipe.h
 *  Sample logging pipeline: the sampling code submits blocks, a small pool of writer threads
 *  formats and stores them through a caller-supplied sink.
 */
#ifndef LOGPIPE_H
#define LOGPIPE_H

#include "blockq.h"

#define LP_MAX_WRITERS 8u

/** Called by a writer thread for every block. May be called from several threads at once. */
typedef void (*lp_sink_fn)(void *ctx, const block_t *blk);

typedef struct {
    blockq_t   queue;
    pthread_t  writer[LP_MAX_WRITERS];
    unsigned   writers;
    lp_sink_fn sink;
    void      *ctx;
    uint32_t   next_seq;                /**< owned by the submitting thread */
} logpipe_t;

/** Start @p writers writer threads (1..LP_MAX_WRITERS). @return 0 on success. */
int      lp_open(logpipe_t *lp, unsigned writers, lp_sink_fn sink, void *ctx);
/** Queue up to BLOCK_SAMPLES samples as one block. Single submitting thread.
 *  @return the block's sequence number, or 0 on error. */
uint32_t lp_submit(logpipe_t *lp, const int16_t *sample, size_t n);
/** Write out everything queued, stop the writers and release resources. */
void     lp_close(logpipe_t *lp);

#endif /* LOGPIPE_H */
