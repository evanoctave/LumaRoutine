/* Every submitted block must reach the sink exactly once, unmodified, and nothing else may.
 * Do not edit: `make test` must pass with this file unchanged. */
#include "logpipe.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define WRITERS    4u
#define STRESS     60000u
#define MAX_SEQ    (STRESS + 100u)

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned char s_seen[MAX_SEQ];
static unsigned s_delivered;

static void fail(const char *what, unsigned value)
{
    printf("  FAIL: %s (%u)\n", what, value);
    fflush(stdout);
    _Exit(1);                          /* the pipeline may be unusable now: do not try to close it */
}

static void sleep_ms(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void sink(void *ctx, const block_t *blk)
{
    (void)ctx;
    pthread_mutex_lock(&s_lock);
    if (blk->seq == 0u || blk->seq >= MAX_SEQ) {
        fail("sink received a block that was never submitted, seq", blk->seq);
    }
    if (blk->count != 1u || blk->sample[0] != (int16_t)(blk->seq % 1000u)) {
        fail("sink received a damaged block, seq", blk->seq);
    }
    if (s_seen[blk->seq]++ != 0u) {
        fail("sink received the same block twice, seq", blk->seq);
    }
    s_delivered++;
    pthread_mutex_unlock(&s_lock);
}

static unsigned delivered(void)
{
    pthread_mutex_lock(&s_lock);
    unsigned n = s_delivered;
    pthread_mutex_unlock(&s_lock);
    return n;
}

static void submit(logpipe_t *lp, uint32_t seq)
{
    int16_t v = (int16_t)(seq % 1000u);
    if (lp_submit(lp, &v, 1u) != seq) {
        fail("lp_submit failed or numbered the block wrongly, seq", seq);
    }
}

int main(void)
{
    static logpipe_t lp;
    uint32_t seq = 0u;

    alarm(20);
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (lp_open(&lp, WRITERS, sink, NULL) != 0) {
        fail("lp_open", 0u);
    }

    printf("test_one_block_while_all_writers_idle\n");
    for (unsigned round = 0; round < 5u; round++) {
        sleep_ms(100);                          /* let every writer go to sleep */
        submit(&lp, ++seq);
        sleep_ms(100);
        if (delivered() != seq) {
            fail("blocks delivered differs from blocks submitted; delivered", delivered());
        }
    }

    printf("test_steady_stream\n");
    for (unsigned i = 0; i < STRESS; i++) {
        submit(&lp, ++seq);
    }
    lp_close(&lp);
    if (delivered() != seq) {
        fail("blocks lost; delivered", delivered());
    }
    printf("all checks passed (%u blocks)\n", (unsigned)seq);
    return 0;
}
