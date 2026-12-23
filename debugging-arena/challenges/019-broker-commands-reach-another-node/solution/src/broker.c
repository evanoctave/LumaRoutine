#include "broker.h"

#include <string.h>

enum { SLOT_EMPTY = 0, SLOT_USED = 1, SLOT_DELETED = 2 };

/* ------------------------------------------------------------------ address index
 *
 * Open addressing with linear probing. A removed entry becomes a tombstone (SLOT_DELETED) so
 * that probe chains running through it stay intact; tombstones are reused by later inserts.
 */

static size_t index_home(uint16_t addr)
{
    /* Bus addresses are handed out in blocks (0x0101, 0x0102, ...), so mix the bits before
     * masking; Knuth's multiplicative constant for 16 bits. */
    uint16_t h = (uint16_t)(addr * 40503u);
    return (size_t)(h >> 11) & (BROKER_INDEX_SLOTS - 1u);
}

static broker_index_slot_t *index_lookup(broker_t *b, uint16_t addr)
{
    size_t i = index_home(addr);

    for (size_t probes = 0; probes < BROKER_INDEX_SLOTS; probes++) {
        broker_index_slot_t *slot = &b->index[i];
        if (slot->state == SLOT_EMPTY) {
            return NULL;                              /* end of the probe chain */
        }
        if (slot->state == SLOT_USED && slot->addr == addr) {
            return slot;
        }
        i = (i + 1u) & (BROKER_INDEX_SLOTS - 1u);
    }
    return NULL;
}

static bool index_insert(broker_t *b, uint16_t addr, broker_session_t *s)
{
    size_t i = index_home(addr);
    broker_index_slot_t *target = NULL;

    for (size_t probes = 0; probes < BROKER_INDEX_SLOTS; probes++) {
        broker_index_slot_t *slot = &b->index[i];
        if (slot->state == SLOT_EMPTY) {
            if (target == NULL) {
                target = slot;
            }
            break;
        }
        if (slot->state == SLOT_DELETED && target == NULL) {
            target = slot;                            /* first tombstone on the chain */
        }
        i = (i + 1u) & (BROKER_INDEX_SLOTS - 1u);
    }
    if (target == NULL) {
        return false;
    }
    target->addr = addr;
    target->session = s;
    target->state = SLOT_USED;
    return true;
}

/* Remove the index entry of a session. Returns false if the session was not indexed. */
static bool index_remove(broker_t *b, const broker_session_t *s)
{
    broker_index_slot_t *slot = index_lookup(b, s->addr);

    if (slot == NULL || slot->session != s) {
        return false;
    }
    slot->state = SLOT_DELETED;
    slot->session = NULL;
    return true;
}

/* ------------------------------------------------------------------ session pool */

static broker_session_t *session_acquire(broker_t *b)
{
    broker_session_t *s = b->free_list;

    if (s == NULL) {
        return NULL;
    }
    b->free_list = s->next;
    s->next = NULL;
    s->prev = b->active_tail;
    if (b->active_tail != NULL) {
        b->active_tail->next = s;
    } else {
        b->active_head = s;
    }
    b->active_tail = s;
    b->active_count++;
    return s;
}

/* Take a session off the active list, scrub it and return the record to the pool. Scrubbing
 * matters: the next node that gets this record must not inherit counters or a link. */
static void session_release(broker_t *b, broker_session_t *s)
{
    if (s->prev != NULL) {
        s->prev->next = s->next;
    } else {
        b->active_head = s->next;
    }
    if (s->next != NULL) {
        s->next->prev = s->prev;
    } else {
        b->active_tail = s->prev;
    }
    b->active_count--;

    memset(s, 0, sizeof *s);
    s->next = b->free_list;
    b->free_list = s;
}

static uint32_t keepalive_deadline(uint32_t now, uint32_t keepalive_s)
{
    return now + keepalive_s + keepalive_s / 2u;      /* 1.5 x keepalive, as agreed with the nodes */
}

static bool deadline_passed(const broker_session_t *s, uint32_t now)
{
    /* Signed difference: correct across the 32-bit wrap of the time base. */
    return (int32_t)(now - s->deadline) >= 0;
}

/* ------------------------------------------------------------------ public interface */

void broker_init(broker_t *b, const broker_ops_t *ops)
{
    memset(b, 0, sizeof *b);
    b->ops = *ops;
    for (size_t i = 0; i < BROKER_MAX_SESSIONS; i++) {
        b->pool[i].next = b->free_list;
        b->free_list = &b->pool[i];
    }
}

int broker_connect(broker_t *b, uint16_t addr, void *link, uint32_t keepalive_s, uint32_t now)
{
    if (addr == 0 || addr == 0xFFFFu || link == NULL || keepalive_s == 0 || keepalive_s > 65535u) {
        return BROKER_EINVAL;
    }

    broker_index_slot_t *slot = index_lookup(b, addr);
    if (slot != NULL) {
        /* Session takeover: the node reconnected before we noticed that its old link died. */
        broker_session_t *s = slot->session;
        if (s->link != link && b->ops.drop != NULL) {
            b->ops.drop(s->link, addr, BROKER_DROP_TAKEOVER);
        }
        s->link = link;
        s->keepalive_s = keepalive_s;
        s->deadline = keepalive_deadline(now, keepalive_s);
        return BROKER_OK;
    }

    broker_session_t *s = session_acquire(b);
    if (s == NULL) {
        return BROKER_EFULL;
    }
    s->addr = addr;
    s->link = link;
    s->keepalive_s = keepalive_s;
    s->deadline = keepalive_deadline(now, keepalive_s);
    s->tx_count = 0;
    if (!index_insert(b, addr, s)) {
        session_release(b, s);                        /* cannot happen: 2 slots per session */
        return BROKER_EFULL;
    }
    return BROKER_OK;
}

int broker_disconnect(broker_t *b, uint16_t addr)
{
    broker_index_slot_t *slot = index_lookup(b, addr);

    if (slot == NULL) {
        return BROKER_ENOENT;
    }
    broker_session_t *s = slot->session;
    (void)index_remove(b, s);
    session_release(b, s);
    return BROKER_OK;
}

int broker_touch(broker_t *b, uint16_t addr, uint32_t now)
{
    broker_index_slot_t *slot = index_lookup(b, addr);

    if (slot == NULL) {
        return BROKER_ENOENT;
    }
    slot->session->deadline = keepalive_deadline(now, slot->session->keepalive_s);
    return BROKER_OK;
}

int broker_send(broker_t *b, uint16_t addr, const uint8_t *payload, size_t len)
{
    broker_index_slot_t *slot = index_lookup(b, addr);

    if (slot == NULL) {
        return BROKER_ENOENT;
    }
    broker_session_t *s = slot->session;
    s->tx_count++;
    b->ops.deliver(s->link, addr, payload, len);
    return BROKER_OK;
}

unsigned broker_tick(broker_t *b, uint32_t now)
{
    unsigned dropped = 0;
    broker_session_t *s = b->active_head;

    while (s != NULL) {
        broker_session_t *next = s->next;             /* s may leave the list below */
        if (deadline_passed(s, now)) {
            if (b->ops.drop != NULL) {
                b->ops.drop(s->link, s->addr, BROKER_DROP_TIMEOUT);
            }
            /* Unindex first: index_remove() finds the slot through s->addr, and
             * session_release() erases that. */
            (void)index_remove(b, s);
            session_release(b, s);
            dropped++;
        }
        s = next;
    }
    return dropped;
}

bool broker_is_connected(const broker_t *b, uint16_t addr)
{
    /* index_lookup() does not modify the broker; the cast only removes the qualifier that the
     * shared helper cannot carry. */
    return index_lookup((broker_t *)(uintptr_t)b, addr) != NULL;
}

size_t broker_session_count(const broker_t *b)
{
    return b->active_count;
}

void broker_dump(const broker_t *b, FILE *fp)
{
    fprintf(fp, "sessions (%lu):\n", (unsigned long)b->active_count);
    for (const broker_session_t *s = b->active_head; s != NULL; s = s->next) {
        fprintf(fp, "  pool[%2ld] addr 0x%04X link %p deadline %lu tx %lu\n",
                (long)(s - b->pool), (unsigned)s->addr, s->link,
                (unsigned long)s->deadline, (unsigned long)s->tx_count);
    }
    fprintf(fp, "index:\n");
    for (size_t i = 0; i < BROKER_INDEX_SLOTS; i++) {
        const broker_index_slot_t *slot = &b->index[i];
        if (slot->state == SLOT_USED) {
            fprintf(fp, "  slot[%2lu] addr 0x%04X -> pool[%2ld]\n", (unsigned long)i,
                    (unsigned)slot->addr, (long)(slot->session - b->pool));
        } else if (slot->state == SLOT_DELETED) {
            fprintf(fp, "  slot[%2lu] (tombstone)\n", (unsigned long)i);
        }
    }
}
