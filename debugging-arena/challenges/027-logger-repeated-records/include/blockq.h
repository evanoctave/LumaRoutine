/** @file blockq.h
 *  Bounded FIFO of sample blocks shared between the sampling side and the writer threads.
 *  All functions are thread-safe.
 */
#ifndef BLOCKQ_H
#define BLOCKQ_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BQ_CAPACITY      8u
#define BLOCK_SAMPLES    8u

typedef struct {
    uint32_t seq;                       /**< 1, 2, 3, ... assigned at submit time */
    uint16_t count;                     /**< valid entries in sample[] */
    int16_t  sample[BLOCK_SAMPLES];
} block_t;

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t  not_empty;
    pthread_cond_t  not_full;
    block_t         slot[BQ_CAPACITY];
    size_t          head;               /**< next slot to fill */
    size_t          tail;               /**< next slot to take */
    size_t          count;              /**< blocks waiting */
    bool            closed;
    uint64_t        idle_us;            /**< total time writers spent waiting for data */
} blockq_t;

int      bq_init(blockq_t *q);
void     bq_destroy(blockq_t *q);
/** Append a copy of @p blk, waiting while the queue is full. @return 0, or -1 if closed. */
int      bq_push(blockq_t *q, const block_t *blk);
/** Take the oldest block, waiting while the queue is empty.
 *  @return 0, or -1 once the queue is closed and drained. */
int      bq_pop(blockq_t *q, block_t *out);
/** No more pushes. Writers drain what is queued and then get -1. */
void     bq_close(blockq_t *q);
size_t   bq_depth(blockq_t *q);
uint64_t bq_idle_us(blockq_t *q);

#endif /* BLOCKQ_H */
