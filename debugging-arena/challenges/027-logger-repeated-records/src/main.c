/* dlog - replays a chamber sampling session through the logging pipeline and audits the output.
 *
 *   dlog [blocks]      default 40 blocks, one every 10 ms
 */
#include "logpipe.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAX_BLOCKS 1000u

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned s_seen[MAX_BLOCKS + 1u];
static unsigned s_written, s_repeats, s_unknown;

static void store_block(void *ctx, const block_t *blk)
{
    (void)ctx;
    pthread_mutex_lock(&s_lock);
    s_written++;
    if (blk->seq == 0u || blk->seq > MAX_BLOCKS) {
        s_unknown++;
        if (s_unknown <= 3u) {
            printf("  record seq=%u count=%u  <- never sampled\n", (unsigned)blk->seq, (unsigned)blk->count);
        }
    } else if (s_seen[blk->seq]++ != 0u) {
        s_repeats++;
        if (s_repeats <= 3u) {
            printf("  record seq=%u  <- already in the log\n", (unsigned)blk->seq);
        }
    }
    pthread_mutex_unlock(&s_lock);
}

static void sleep_ms(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void report(logpipe_t *lp, unsigned submitted)
{
    size_t depth = bq_depth(&lp->queue);
    pthread_mutex_lock(&s_lock);
    printf("submitted %u, written %u, repeated %u, never sampled %u, queue depth %zu\n",
           submitted, s_written, s_repeats, s_unknown, depth);
    pthread_mutex_unlock(&s_lock);
}

int main(int argc, char **argv)
{
    unsigned blocks = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 10) : 40u;
    static logpipe_t lp;

    if (blocks > MAX_BLOCKS || lp_open(&lp, 4u, store_block, NULL) != 0) {
        fprintf(stderr, "usage: dlog [blocks <= %u]\n", MAX_BLOCKS);
        return 2;
    }
    for (unsigned b = 0; b < blocks; b++) {
        int16_t s[BLOCK_SAMPLES];
        for (unsigned i = 0; i < BLOCK_SAMPLES; i++) {
            s[i] = (int16_t)(2150 + (int)((b * 7u + i) % 40u));    /* centi-degrees */
        }
        (void)lp_submit(&lp, s, BLOCK_SAMPLES);
        sleep_ms(10);
        if (bq_depth(&lp.queue) > BQ_CAPACITY) {                  /* cannot happen */
            report(&lp, b + 1u);
            printf("queue state is impossible, giving up\n");
            fflush(stdout);
            _Exit(1);
        }
    }
    report(&lp, blocks);
    lp_close(&lp);
    printf("idle time: %llu ms\n", (unsigned long long)(lp.queue.idle_us / 1000u));
    if (s_written != blocks || s_repeats != 0u || s_unknown != 0u) {
        printf("LOG IS WRONG\n");
        return 1;
    }
    printf("log is complete and clean\n");
    return 0;
}
