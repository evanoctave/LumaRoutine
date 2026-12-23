#include "lease.h"

#include <stdio.h>
#include <string.h>

int lease_init(lease_table_t *t, const lease_ops_t *ops)
{
    if (t == NULL || ops == NULL || ops->probe == NULL) {
        return -1;
    }
    memset(t, 0, sizeof *t);
    t->ops = *ops;
    return pthread_mutex_init(&t->lock, NULL) == 0 ? 0 : -1;
}

void lease_destroy(lease_table_t *t)
{
    pthread_mutex_destroy(&t->lock);
}

/* The helpers below expect t->lock to be held. */

static int find_uid(const lease_table_t *t, uint64_t uid)
{
    for (unsigned i = 0; i < LEASE_SLOTS; i++) {
        if (t->slot[i].state == SLOT_LEASED && t->slot[i].uid == uid) {
            return (int)i;
        }
    }
    return -1;
}

static int find_free(const lease_table_t *t)
{
    for (unsigned i = 0; i < LEASE_SLOTS; i++) {
        if (t->slot[i].state == SLOT_FREE) {
            return (int)i;
        }
    }
    return -1;
}

static void commit(lease_table_t *t, int i, uint64_t uid)
{
    t->slot[i].state = SLOT_LEASED;
    t->slot[i].uid = uid;
    t->slot[i].renewals = 0u;
}

static uint8_t addr_of(int i)
{
    return (uint8_t)(LEASE_FIRST_ADDR + (unsigned)i);
}

int lease_request(lease_table_t *t, uint64_t uid, uint8_t *addr_out)
{
    pthread_mutex_lock(&t->lock);
    int i = find_uid(t, uid);
    if (i >= 0) {
        t->slot[i].renewals++;
        *addr_out = addr_of(i);
        pthread_mutex_unlock(&t->lock);
        return LEASE_OK;
    }

    for (;;) {
        i = find_free(t);
        if (i < 0) {
            pthread_mutex_unlock(&t->lock);
            return LEASE_FULL;
        }

        /* Reserve the address before letting go of the lock: from here until the outcome is
         * known, no other request may consider this slot free. */
        t->slot[i].state = SLOT_PENDING;

        /* The probe is slow: let other requests, lookups and releases run meanwhile. */
        pthread_mutex_unlock(&t->lock);
        int occupied = t->ops.probe(t->ops.ctx, addr_of(i));
        pthread_mutex_lock(&t->lock);

        if (!occupied) {
            break;
        }
        t->slot[i].state = SLOT_FOREIGN;
    }

    commit(t, i, uid);
    *addr_out = addr_of(i);
    pthread_mutex_unlock(&t->lock);
    return LEASE_OK;
}

int lease_lookup(lease_table_t *t, uint64_t uid, uint8_t *addr_out)
{
    pthread_mutex_lock(&t->lock);
    int i = find_uid(t, uid);
    if (i >= 0) {
        *addr_out = addr_of(i);
    }
    pthread_mutex_unlock(&t->lock);
    return i >= 0 ? LEASE_OK : LEASE_UNKNOWN;
}

int lease_release(lease_table_t *t, uint64_t uid)
{
    pthread_mutex_lock(&t->lock);
    int i = find_uid(t, uid);
    if (i >= 0) {
        memset(&t->slot[i], 0, sizeof t->slot[i]);
    }
    pthread_mutex_unlock(&t->lock);
    return i >= 0 ? LEASE_OK : LEASE_UNKNOWN;
}

unsigned lease_count(lease_table_t *t)
{
    unsigned n = 0u;
    pthread_mutex_lock(&t->lock);
    for (unsigned i = 0; i < LEASE_SLOTS; i++) {
        n += t->slot[i].state == SLOT_LEASED ? 1u : 0u;
    }
    pthread_mutex_unlock(&t->lock);
    return n;
}

int lease_format(lease_table_t *t, char *buf, size_t cap)
{
    int total = 0;
    pthread_mutex_lock(&t->lock);
    for (unsigned i = 0; i < LEASE_SLOTS; i++) {
        const lease_slot_t *s = &t->slot[i];
        if (s->state == SLOT_FREE || s->state == SLOT_PENDING) {
            continue;
        }
        size_t used = (size_t)total < cap ? (size_t)total : cap;
        int n;
        if (s->state == SLOT_FOREIGN) {
            n = snprintf(buf + used, cap - used, "  0x%02X  (foreign device)\n", addr_of((int)i));
        } else {
            n = snprintf(buf + used, cap - used, "  0x%02X  uid %016llX\n", addr_of((int)i),
                         (unsigned long long)s->uid);
        }
        if (n < 0) {
            break;
        }
        total += n;
    }
    pthread_mutex_unlock(&t->lock);
    return total;
}
