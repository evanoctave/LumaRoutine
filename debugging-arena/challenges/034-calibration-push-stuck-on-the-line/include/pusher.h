/**
 * @file pusher.h
 * @brief Writes a calibration table into a sensor module, block by block.
 *
 * The module accepts several blocks before it has answered the first one, so the pusher
 * keeps up to PUSH_WINDOW blocks "in flight". Every block is answered exactly once, with
 * success or with a rejection, by a call to pusher_on_reply() from the link's receive
 * thread.
 *
 * Threading: pusher_push() is called by one thread at a time. pusher_on_reply() is called
 * from another thread, at any moment after the send function has been entered for that
 * block, including before the send function has returned.
 */
#ifndef PUSHER_H
#define PUSHER_H

#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#define PUSH_BLOCK_SIZE 32u
#define PUSH_WINDOW     4u
#define PUSH_MAX_TABLE  4096u

enum {
    PUSH_OK         =  0,
    PUSH_E_ARG      = -1,
    PUSH_E_LINK     = -2,   /**< the send function failed            */
    PUSH_E_REJECTED = -3    /**< the module refused at least a block */
};

typedef enum {
    PUSH_EV_WINDOW_FULL,    /**< no free slot: the pusher is about to block          */
    PUSH_EV_DRAINING,       /**< all blocks sent, replies outstanding: about to block */
    PUSH_EV_DONE            /**< the push has finished                                */
} push_event_t;

/** Send one block. @return 0 on success. A block that was not sent is never answered. */
typedef int (*push_send_fn)(void *ctx, unsigned block, const uint8_t *data, size_t len);

/** Progress notification, called on the thread that runs pusher_push(). @p in_flight is
 *  the number of unanswered blocks at the time of the call. */
typedef void (*push_event_fn)(void *ctx, push_event_t ev, unsigned in_flight);

/** All members are private to pusher.c. */
typedef struct {
    pthread_mutex_t mu;
    pthread_cond_t  replied;      /* signalled for every reply          */
    atomic_uint     in_flight;    /* blocks sent and not yet answered   */
    atomic_uint     rejected;     /* rejections during the current push */
    atomic_uint     acked_total;  /* successful replies since init      */
    push_send_fn    send;
    void           *send_ctx;
    push_event_fn   event;
    void           *event_ctx;
} pusher_t;

/** @p event may be NULL. @return PUSH_OK or PUSH_E_ARG. */
int pusher_init(pusher_t *p, push_send_fn send, void *send_ctx,
                push_event_fn event, void *event_ctx);
void pusher_destroy(pusher_t *p);

/**
 * Write @p len bytes (1..PUSH_MAX_TABLE) to the module and wait until every block that was
 * sent has been answered.
 */
int pusher_push(pusher_t *p, const uint8_t *table, size_t len);

/** A reply arrived. @p status is 0 for success, anything else for a rejection. */
void pusher_on_reply(pusher_t *p, unsigned block, int status);

/** Number of blocks acknowledged since pusher_init(). */
unsigned pusher_acked_total(pusher_t *p);

#endif /* PUSHER_H */
