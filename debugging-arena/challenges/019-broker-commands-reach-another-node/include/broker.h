/**
 * @file broker.h
 * @brief Session table of the field-bus command broker.
 *
 * The broker keeps one *session* per connected field node. A node is identified by its 16-bit
 * bus address (1..0xFFFE). The transport layer (TCP, serial, radio - not part of this module)
 * tells the broker when a node connects, disconnects or sends anything, and the broker tells
 * the transport on which *link* to send a command for a given address.
 *
 * Sessions end in three ways:
 *   - the node disconnects                          -> broker_disconnect()
 *   - the node is silent for 1.5 x its keepalive    -> broker_tick() drops it (BROKER_DROP_TIMEOUT)
 *   - the same address connects on a new link       -> the old link is dropped (BROKER_DROP_TAKEOVER)
 *
 * No dynamic allocation: all state lives in a caller-provided `broker_t`. Not thread-safe; the
 * daemon calls everything from its single event loop.
 */
#ifndef BROKER_H
#define BROKER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define BROKER_MAX_SESSIONS 16
#define BROKER_INDEX_SLOTS  32      /**< power of two, at least 2 x BROKER_MAX_SESSIONS */

#define BROKER_OK       0
#define BROKER_EINVAL (-1)          /**< bad address, link or keepalive */
#define BROKER_ENOENT (-2)          /**< no session for this address */
#define BROKER_EFULL  (-3)          /**< all sessions in use */

#define BROKER_DROP_TIMEOUT  1
#define BROKER_DROP_TAKEOVER 2

/** Send `len` bytes of `payload` on `link` (the transport's handle of one connection). */
typedef void (*broker_deliver_fn)(void *link, uint16_t addr, const uint8_t *payload, size_t len);

/** The broker gave up `link`; the transport must close it. `reason` is BROKER_DROP_*. */
typedef void (*broker_drop_fn)(void *link, uint16_t addr, int reason);

typedef struct {
    broker_deliver_fn deliver;      /**< required */
    broker_drop_fn    drop;         /**< may be NULL */
} broker_ops_t;

/** One connected node. Internal; exposed only so that broker_t can be allocated statically. */
typedef struct broker_session {
    uint16_t addr;                  /**< 0 while the record is on the free list */
    void    *link;
    uint32_t keepalive_s;
    uint32_t deadline;              /**< time at which the session expires */
    uint32_t tx_count;
    struct broker_session *prev;    /**< active list, oldest connection first */
    struct broker_session *next;    /**< active list, or free list */
} broker_session_t;

/** One slot of the address index (open addressing, linear probing). Internal. */
typedef struct {
    uint16_t          addr;
    uint8_t           state;
    broker_session_t *session;
} broker_index_slot_t;

typedef struct {
    broker_ops_t        ops;
    broker_session_t    pool[BROKER_MAX_SESSIONS];
    broker_session_t   *free_list;
    broker_session_t   *active_head;
    broker_session_t   *active_tail;
    size_t              active_count;
    broker_index_slot_t index[BROKER_INDEX_SLOTS];
} broker_t;

/** Initialise a broker. `ops->deliver` must not be NULL. */
void broker_init(broker_t *b, const broker_ops_t *ops);

/**
 * @brief A node connected on `link`.
 *
 * If the address already has a session, the old link is dropped with BROKER_DROP_TAKEOVER and
 * the session continues on the new link.
 * @param keepalive_s  1..65535 seconds
 * @param now          current time in seconds (any epoch; wraps correctly)
 * @return BROKER_OK, BROKER_EINVAL or BROKER_EFULL
 */
int broker_connect(broker_t *b, uint16_t addr, void *link, uint32_t keepalive_s, uint32_t now);

/** The node disconnected in an orderly way. @return BROKER_OK or BROKER_ENOENT */
int broker_disconnect(broker_t *b, uint16_t addr);

/** Something was received from the node: restart its keepalive timer. */
int broker_touch(broker_t *b, uint16_t addr, uint32_t now);

/**
 * @brief Send a command to a node.
 * @return BROKER_OK after ops->deliver() was called with the node's link, or BROKER_ENOENT if
 *         the address has no session (nothing is delivered)
 */
int broker_send(broker_t *b, uint16_t addr, const uint8_t *payload, size_t len);

/**
 * @brief Drop every session whose keepalive deadline has passed.
 * @return number of sessions dropped
 */
unsigned broker_tick(broker_t *b, uint32_t now);

/** @return true if the address currently has a session */
bool broker_is_connected(const broker_t *b, uint16_t addr);

/** @return number of sessions */
size_t broker_session_count(const broker_t *b);

/** Debugging aid: print the session list and the occupied index slots. */
void broker_dump(const broker_t *b, FILE *fp);

#endif /* BROKER_H */
