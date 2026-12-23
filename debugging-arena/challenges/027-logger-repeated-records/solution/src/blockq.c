#include "blockq.h"

#include <string.h>
#include <time.h>

static uint64_t now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

int bq_init(blockq_t *q)
{
    memset(q, 0, sizeof *q);
    if (pthread_mutex_init(&q->lock, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&q->not_empty, NULL) != 0) {
        pthread_mutex_destroy(&q->lock);
        return -1;
    }
    if (pthread_cond_init(&q->not_full, NULL) != 0) {
        pthread_cond_destroy(&q->not_empty);
        pthread_mutex_destroy(&q->lock);
        return -1;
    }
    return 0;
}

void bq_destroy(blockq_t *q)
{
    pthread_cond_destroy(&q->not_full);
    pthread_cond_destroy(&q->not_empty);
    pthread_mutex_destroy(&q->lock);
}

int bq_push(blockq_t *q, const block_t *blk)
{
    pthread_mutex_lock(&q->lock);
    while (q->count == BQ_CAPACITY && !q->closed) {
        pthread_cond_wait(&q->not_full, &q->lock);
    }
    if (q->closed) {
        pthread_mutex_unlock(&q->lock);
        return -1;
    }
    q->slot[q->head] = *blk;
    q->head = (q->head + 1u) % BQ_CAPACITY;
    q->count++;
    /* Wake every idle writer: broadcast also covers the shutdown path. */
    pthread_cond_broadcast(&q->not_empty);
    pthread_mutex_unlock(&q->lock);
    return 0;
}

int bq_pop(blockq_t *q, block_t *out)
{
    pthread_mutex_lock(&q->lock);
    while (q->count == 0u && !q->closed) {
        /* Account the time spent idle, shown by the "stats" command. */
        uint64_t start = now_us();
        pthread_cond_wait(&q->not_empty, &q->lock);
        q->idle_us += now_us() - start;
    }
    if (q->closed && q->count == 0u) {
        pthread_mutex_unlock(&q->lock);
        return -1;
    }
    *out = q->slot[q->tail];
    q->tail = (q->tail + 1u) % BQ_CAPACITY;
    q->count--;
    pthread_cond_signal(&q->not_full);
    pthread_mutex_unlock(&q->lock);
    return 0;
}

void bq_close(blockq_t *q)
{
    pthread_mutex_lock(&q->lock);
    q->closed = true;
    pthread_cond_broadcast(&q->not_empty);
    pthread_cond_broadcast(&q->not_full);
    pthread_mutex_unlock(&q->lock);
}

size_t bq_depth(blockq_t *q)
{
    pthread_mutex_lock(&q->lock);
    size_t n = q->count;
    pthread_mutex_unlock(&q->lock);
    return n;
}

uint64_t bq_idle_us(blockq_t *q)
{
    pthread_mutex_lock(&q->lock);
    uint64_t n = q->idle_us;
    pthread_mutex_unlock(&q->lock);
    return n;
}
