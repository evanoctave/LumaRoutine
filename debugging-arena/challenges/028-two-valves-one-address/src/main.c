/* valved - commissioning demo: a power strip comes back and six valve nodes announce
 * themselves at the same moment. A maintenance laptop sits at address 0x11. */
#include "lease.h"

#include <stdio.h>
#include <time.h>

#define NODES 6u

typedef struct {
    lease_table_t *table;
    uint64_t       uid;
    uint8_t        addr;
    int            status;
} node_t;

static int bus_probe(void *ctx, uint8_t addr)
{
    (void)ctx;
    struct timespec ts = { 0, 100 * 1000000L };     /* request, then wait out the reply window */
    nanosleep(&ts, NULL);
    return addr == 0x11u;
}

static void *announce(void *arg)
{
    node_t *n = arg;
    n->status = lease_request(n->table, n->uid, &n->addr);
    return NULL;
}

int main(void)
{
    static lease_table_t table;
    const lease_ops_t ops = { bus_probe, NULL };
    node_t node[NODES];
    pthread_t tid[NODES];

    if (lease_init(&table, &ops) != 0) {
        return 2;
    }
    for (unsigned i = 0; i < NODES; i++) {
        node[i] = (node_t){ &table, 0x00A1B2C300000001ull + i, 0u, LEASE_FULL };
        if (pthread_create(&tid[i], NULL, announce, &node[i]) != 0) {
            return 2;
        }
    }
    for (unsigned i = 0; i < NODES; i++) {
        pthread_join(tid[i], NULL);
    }

    unsigned clashes = 0u;
    for (unsigned i = 0; i < NODES; i++) {
        printf("node %016llX -> %s 0x%02X\n", (unsigned long long)node[i].uid,
               node[i].status == LEASE_OK ? "address" : "REFUSED", node[i].addr);
        for (unsigned j = 0; j < i; j++) {
            clashes += node[i].status == LEASE_OK && node[j].status == LEASE_OK &&
                       node[i].addr == node[j].addr;
        }
    }
    char text[1024];
    (void)lease_format(&table, text, sizeof text);
    printf("lease table (%u leases):\n%s", lease_count(&table), text);
    lease_destroy(&table);
    if (clashes != 0u) {
        printf("ADDRESS CLASH ON THE BUS\n");
        return 1;
    }
    return 0;
}
