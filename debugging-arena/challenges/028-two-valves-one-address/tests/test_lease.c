/* Lease tests with a scripted bus. Do not edit: `make test` must pass with this file unchanged. */
#include "lease.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int g_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            if (g_failures++ < 6) {                                          \
                printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            }                                                                \
        }                                                                    \
    } while (0)

/* A bus whose probes can be made to overlap: with `rendezvous` set to N, a probe does not
 * return until N probes are in flight at once (or two seconds pass). */
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t  cond;
    unsigned        rendezvous, in_flight, arrived;
    int             timed_out;
    uint8_t         foreign;            /* address that answers, 0 = none */
    unsigned        probes;
} bus_t;

static bus_t bus = { .lock = PTHREAD_MUTEX_INITIALIZER, .cond = PTHREAD_COND_INITIALIZER };

static int probe(void *ctx, uint8_t addr)
{
    bus_t *b = ctx;
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += 2;

    pthread_mutex_lock(&b->lock);
    b->probes++;
    b->arrived++;
    pthread_cond_broadcast(&b->cond);
    while (b->arrived < b->rendezvous && !b->timed_out) {
        if (pthread_cond_timedwait(&b->cond, &b->lock, &until) == ETIMEDOUT) {
            b->timed_out = 1;
            pthread_cond_broadcast(&b->cond);
        }
    }
    int occupied = addr == b->foreign;
    pthread_mutex_unlock(&b->lock);
    return occupied;
}

static void bus_script(unsigned rendezvous, uint8_t foreign)
{
    bus.rendezvous = rendezvous;
    bus.arrived = 0u;
    bus.timed_out = 0;
    bus.foreign = foreign;
    bus.probes = 0u;
}

typedef struct {
    lease_table_t *table;
    uint64_t       uid;
    uint8_t        addr;
    int            status;
} req_t;

static void *do_request(void *arg)
{
    req_t *r = arg;
    r->status = lease_request(r->table, r->uid, &r->addr);
    return NULL;
}

static void run_together(req_t *r, unsigned n)
{
    pthread_t tid[LEASE_SLOTS];
    for (unsigned i = 0; i < n; i++) {
        if (pthread_create(&tid[i], NULL, do_request, &r[i]) != 0) {
            _exit(2);
        }
    }
    for (unsigned i = 0; i < n; i++) {
        pthread_join(tid[i], NULL);
    }
}

static void check_consistent(lease_table_t *t, const req_t *r, unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        uint8_t a = 0u;
        CHECK(r[i].status == LEASE_OK);
        CHECK(lease_lookup(t, r[i].uid, &a) == LEASE_OK && a == r[i].addr);
        CHECK(r[i].addr >= LEASE_FIRST_ADDR && r[i].addr < LEASE_FIRST_ADDR + LEASE_SLOTS);
        for (unsigned j = 0; j < i; j++) {
            if (r[i].addr == r[j].addr) {
                if (g_failures++ < 6) {
                    printf("  FAIL: two nodes were given address 0x%02X\n", r[i].addr);
                }
                break;
            }
        }
    }
    CHECK(lease_count(t) == n);
}

static const lease_ops_t OPS = { probe, &bus };

static void test_basics(void)
{
    printf("test_basics\n");
    static lease_table_t t;
    CHECK(lease_init(&t, &OPS) == 0);
    bus_script(0u, LEASE_FIRST_ADDR);
    uint8_t a = 0u, b = 0u;
    CHECK(lease_request(&t, 7u, &a) == LEASE_OK && a == LEASE_FIRST_ADDR + 1u);
    CHECK(lease_request(&t, 7u, &b) == LEASE_OK && b == a);
    CHECK(lease_count(&t) == 1u);
    CHECK(lease_release(&t, 7u) == LEASE_OK);
    CHECK(lease_lookup(&t, 7u, &a) == LEASE_UNKNOWN);
    CHECK(lease_count(&t) == 0u);
    lease_destroy(&t);
}

static void test_two_nodes_announce_together(uint8_t foreign)
{
    printf("test_two_nodes_announce_together%s\n", foreign ? " (with a foreign device)" : "");
    static lease_table_t t;
    CHECK(lease_init(&t, &OPS) == 0);
    bus_script(2u, foreign);
    req_t r[2] = { { &t, 0xA1u, 0u, 0 }, { &t, 0xB2u, 0u, 0 } };
    run_together(r, 2u);
    if (bus.timed_out) {
        printf("  FAIL: the second node's probe could not start while the first was in flight\n");
        g_failures++;
    }
    check_consistent(&t, r, 2u);
    for (unsigned i = 0; foreign != 0u && i < 2u; i++) {
        CHECK(r[i].addr != foreign);
    }
    lease_destroy(&t);
}

static void test_full_house(void)
{
    printf("test_full_house\n");
    static lease_table_t t;
    CHECK(lease_init(&t, &OPS) == 0);
    bus_script(LEASE_SLOTS, 0u);
    req_t r[LEASE_SLOTS];
    for (unsigned i = 0; i < LEASE_SLOTS; i++) {
        r[i] = (req_t){ &t, 1000u + i, 0u, 0 };
    }
    run_together(r, LEASE_SLOTS);
    CHECK(!bus.timed_out);
    check_consistent(&t, r, LEASE_SLOTS);
    bus_script(0u, 0u);
    uint8_t a;
    CHECK(lease_request(&t, 5555u, &a) == LEASE_FULL);
    lease_destroy(&t);
}

int main(void)
{
    alarm(25);
    setvbuf(stdout, NULL, _IOLBF, 0);
    test_basics();
    test_two_nodes_announce_together(0u);
    test_two_nodes_announce_together(LEASE_FIRST_ADDR);
    test_full_house();
    if (g_failures != 0) {
        printf("%d check(s) FAILED\n", g_failures);
        return 1;
    }
    printf("all checks passed\n");
    return 0;
}
