#include "logpipe.h"

#include <string.h>

static void *writer_main(void *arg)
{
    logpipe_t *lp = arg;
    block_t blk;

    while (bq_pop(&lp->queue, &blk) == 0) {
        lp->sink(lp->ctx, &blk);
    }
    return NULL;
}

int lp_open(logpipe_t *lp, unsigned writers, lp_sink_fn sink, void *ctx)
{
    if (writers == 0u || writers > LP_MAX_WRITERS || sink == NULL) {
        return -1;
    }
    memset(lp, 0, sizeof *lp);
    if (bq_init(&lp->queue) != 0) {
        return -1;
    }
    lp->sink = sink;
    lp->ctx = ctx;
    lp->next_seq = 1u;
    for (unsigned i = 0; i < writers; i++) {
        if (pthread_create(&lp->writer[i], NULL, writer_main, lp) != 0) {
            lp_close(lp);
            return -1;
        }
        lp->writers++;
    }
    return 0;
}

uint32_t lp_submit(logpipe_t *lp, const int16_t *sample, size_t n)
{
    if (n == 0u || n > BLOCK_SAMPLES) {
        return 0u;
    }
    block_t blk;
    memset(&blk, 0, sizeof blk);
    blk.seq = lp->next_seq;
    blk.count = (uint16_t)n;
    memcpy(blk.sample, sample, n * sizeof sample[0]);
    if (bq_push(&lp->queue, &blk) != 0) {
        return 0u;
    }
    lp->next_seq++;
    return blk.seq;
}

void lp_close(logpipe_t *lp)
{
    bq_close(&lp->queue);
    for (unsigned i = 0; i < lp->writers; i++) {
        pthread_join(lp->writer[i], NULL);
    }
    bq_destroy(&lp->queue);
}
