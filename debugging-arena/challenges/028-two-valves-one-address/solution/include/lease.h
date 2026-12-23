/** @file lease.h
 *  Short-address leases for nodes on a multi-drop valve bus.
 *
 *  A node announces itself with its 64-bit factory UID and is given a short bus address.
 *  Before an address is handed out it is probed on the bus, so that a manually configured
 *  device that already answers there is never doubled.
 *
 *  All functions are thread-safe. The transport delivers at most one outstanding request per
 *  UID, but requests from different nodes are served concurrently: a probe takes about
 *  100 ms, and one node's probe must not hold up the others.
 */
#ifndef LEASE_H
#define LEASE_H

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#define LEASE_FIRST_ADDR 0x10u
#define LEASE_SLOTS      16u

typedef enum {
    LEASE_OK = 0,
    LEASE_FULL = -1,        /**< no free address */
    LEASE_UNKNOWN = -2      /**< no lease for this UID */
} lease_status_t;

typedef struct {
    /** Ask the bus whether something already answers at @p addr. Blocks. Returns non-zero
     *  if the address is occupied. */
    int (*probe)(void *ctx, uint8_t addr);
    void *ctx;
} lease_ops_t;

typedef enum {
    SLOT_FREE = 0,
    SLOT_PENDING,           /**< reserved by a request whose probe is still running */
    SLOT_LEASED,
    SLOT_FOREIGN            /**< something we did not assign answers there */
} slot_state_t;

typedef struct {
    slot_state_t state;
    uint64_t     uid;
    unsigned     renewals;
} lease_slot_t;

typedef struct {
    pthread_mutex_t lock;
    lease_ops_t     ops;
    lease_slot_t    slot[LEASE_SLOTS];
} lease_table_t;

int      lease_init(lease_table_t *t, const lease_ops_t *ops);
void     lease_destroy(lease_table_t *t);
/** Obtain (or renew) the lease of @p uid. */
int      lease_request(lease_table_t *t, uint64_t uid, uint8_t *addr_out);
int      lease_lookup(lease_table_t *t, uint64_t uid, uint8_t *addr_out);
int      lease_release(lease_table_t *t, uint64_t uid);
/** Number of UIDs that hold a lease. */
unsigned lease_count(lease_table_t *t);
/** Human-readable table. @return characters that were needed, like snprintf. */
int      lease_format(lease_table_t *t, char *buf, size_t cap);

#endif /* LEASE_H */
