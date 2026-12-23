/*
 * mempool_demo - passing fixed-size messages by pointer, the classic firmware use of a pool.
 *
 * A "receiver" (on a microcontroller: an interrupt handler) takes a block from the pool, fills in
 * a message and puts the *pointer* into a small queue. The main loop takes pointers out of the
 * queue, handles the messages and gives the blocks back. No message is ever copied, the pool can
 * never fragment, and when a burst arrives faster than the main loop drains it the pool runs
 * empty in a controlled, countable way instead of corrupting memory.
 *
 * Hosted example (prints with stdio). Build and run:  make && ./build/mempool_demo
 */
#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "eos/mempool.h"

/* One received frame. The size of this struct decides the block size. */
typedef struct message {
    uint32_t sequence;
    uint8_t length;
    uint8_t payload[20];
} message_t;

enum { MESSAGE_COUNT = 4, QUEUE_SLOTS = MESSAGE_COUNT };

/* Storage is sized at compile time and aligned so that exactly MESSAGE_COUNT blocks fit. */
static alignas(max_align_t) unsigned char g_storage[EOS_MEMPOOL_BUFFER_SIZE(sizeof(message_t), MESSAGE_COUNT)];
static eos_mempool_t g_pool;

/* A minimal pointer queue (single context here; see ../ringbuf for a real one). */
static message_t *g_queue[QUEUE_SLOTS];
static size_t g_queue_head, g_queue_count;
static uint32_t g_dropped;

static void queue_put(message_t *m)
{
    g_queue[(g_queue_head + g_queue_count) % QUEUE_SLOTS] = m;
    g_queue_count++;
}

static message_t *queue_get(void)
{
    message_t *m = g_queue[g_queue_head];
    g_queue_head = (g_queue_head + 1u) % QUEUE_SLOTS;
    g_queue_count--;
    return m;
}

/* What the receive interrupt would do when a frame arrives. */
static void on_frame_received(uint32_t sequence)
{
    message_t *m = eos_mempool_alloc(&g_pool);
    if (m == NULL) {
        g_dropped++; /* pool empty: drop the frame, keep running */
        return;
    }
    m->sequence = sequence;
    m->length = (uint8_t)snprintf((char *)m->payload, sizeof m->payload, "frame %lu",
                                  (unsigned long)sequence);
    queue_put(m);
}

/* What the main loop does with each queued message. */
static void drain(size_t max_messages)
{
    while ((g_queue_count > 0u) && (max_messages > 0u)) {
        message_t *m = queue_get();
        printf("  handled #%lu \"%s\" (%u bytes)\n", (unsigned long)m->sequence,
               (const char *)m->payload, (unsigned)m->length);
        if (eos_mempool_free(&g_pool, m) != EOS_OK) {
            printf("  BUG: free failed\n");
        }
        max_messages--;
    }
}

static void print_stats(const char *when)
{
    eos_mempool_stats_t s;
    if (eos_mempool_get_stats(&g_pool, &s) != EOS_OK) {
        return;
    }
    printf("%s: in use %zu/%zu, high water %zu, failed allocs %lu, rejected frees %lu\n", when,
           s.in_use, s.capacity, s.high_water, (unsigned long)s.alloc_failures,
           (unsigned long)s.free_errors);
}

int main(void)
{
    eos_status_t st = eos_mempool_init(&g_pool, g_storage, sizeof g_storage, sizeof(message_t));
    if (st != EOS_OK) {
        printf("init failed: %s\n", eos_status_str(st));
        return 1;
    }
    printf("pool: %zu blocks of %zu bytes (message is %zu bytes) in a %zu-byte buffer\n",
           eos_mempool_capacity(&g_pool), eos_mempool_block_size(&g_pool), sizeof(message_t),
           sizeof g_storage);

    printf("steady state: one frame in, one frame out\n");
    for (uint32_t seq = 1u; seq <= 3u; seq++) {
        on_frame_received(seq);
        drain(1u);
    }
    print_stats("after steady state");

    printf("burst: six frames arrive before the main loop runs\n");
    for (uint32_t seq = 4u; seq <= 9u; seq++) {
        on_frame_received(seq);
    }
    print_stats("after burst");
    printf("  frames dropped by the receiver: %lu\n", (unsigned long)g_dropped);
    drain(QUEUE_SLOTS);

    printf("a bug: freeing the same message twice\n");
    message_t *m = eos_mempool_alloc(&g_pool);
    st = eos_mempool_free(&g_pool, m);
    printf("  first free:  %s\n", eos_status_name(st));
    st = eos_mempool_free(&g_pool, m);
    printf("  second free: %s (%s)\n", eos_status_name(st), eos_status_str(st));
    print_stats("at exit");

    return (eos_mempool_check(&g_pool) == EOS_OK) ? 0 : 1;
}
