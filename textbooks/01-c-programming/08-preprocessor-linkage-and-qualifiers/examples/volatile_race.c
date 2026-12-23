/* Two threads increment two counters. The volatile one is a DELIBERATE DATA
 * RACE (undefined behaviour); the atomic one is correct. The volatile total
 * differs from run to run. */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#define ROUNDS 1000000u

static volatile unsigned racy;
static atomic_uint safe;

static void *worker(void *arg)
{
    (void)arg;
    for (unsigned i = 0; i < ROUNDS; i++) {
        racy++; /* load, add, store: another thread can slip in between */
        atomic_fetch_add_explicit(&safe, 1u, memory_order_relaxed);
    }
    return NULL;
}

int main(void)
{
    pthread_t t[2];
    for (int i = 0; i < 2; i++) {
        if (pthread_create(&t[i], NULL, worker, NULL) != 0) {
            return 1;
        }
    }
    for (int i = 0; i < 2; i++) {
        pthread_join(t[i], NULL);
    }
    printf("expected %u, volatile %u, atomic %u\n", 2u * ROUNDS, racy,
           atomic_load(&safe));
    return 0;
}
