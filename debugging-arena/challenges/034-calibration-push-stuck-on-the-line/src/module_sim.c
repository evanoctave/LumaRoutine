/* Simulated sensor module. See include/module_sim.h. */
#include "module_sim.h"

#include <string.h>
#include <time.h>

static void spin_ns(long ns)
{
    struct timespec a, b;

    clock_gettime(CLOCK_MONOTONIC, &a);
    do {
        clock_gettime(CLOCK_MONOTONIC, &b);
    } while ((b.tv_sec - a.tv_sec) * 1000000000L + (b.tv_nsec - a.tv_nsec) < ns);
}

static void *module_main(void *arg)
{
    module_sim_t *m = arg;

    pthread_mutex_lock(&m->mu);
    for (;;) {
        while (m->count == 0u && !m->stop) {
            pthread_cond_wait(&m->work, &m->mu);
        }
        if (m->count == 0u && m->stop) {
            break;
        }
        pthread_mutex_unlock(&m->mu);

        /* EEPROM page write: 0 to 15 microseconds in this model (an unchanged page is
         * answered almost at once). */
        m->seed = m->seed * 1103515245u + 12345u;
        spin_ns((long)((m->seed >> 16) % 15000u));

        unsigned done[MODULE_SIM_QUEUE];
        pthread_mutex_lock(&m->mu);
        const unsigned n = m->count;
        memcpy(done, m->queue, n * sizeof done[0]);
        m->count = 0u;
        pthread_mutex_unlock(&m->mu);

        for (unsigned i = 0; i < n; i++) {
            pusher_on_reply(m->owner, done[i], 0);
        }
        pthread_mutex_lock(&m->mu);
    }
    pthread_mutex_unlock(&m->mu);
    return NULL;
}

int module_sim_start(module_sim_t *m, pusher_t *owner, unsigned seed)
{
    memset(m, 0, sizeof *m);
    pthread_mutex_init(&m->mu, NULL);
    pthread_cond_init(&m->work, NULL);
    m->owner = owner;
    m->seed = seed;
    return pthread_create(&m->thread, NULL, module_main, m);
}

void module_sim_stop(module_sim_t *m)
{
    pthread_mutex_lock(&m->mu);
    m->stop = true;
    pthread_cond_signal(&m->work);
    pthread_mutex_unlock(&m->mu);
    pthread_join(m->thread, NULL);
    pthread_cond_destroy(&m->work);
    pthread_mutex_destroy(&m->mu);
}

int module_sim_send(void *ctx, unsigned block, const uint8_t *data, size_t len)
{
    module_sim_t *m = ctx;
    int           rc = -1;

    pthread_mutex_lock(&m->mu);
    if (m->count < MODULE_SIM_QUEUE) {
        for (size_t i = 0; i < len; i++) {
            m->checksum = m->checksum * 31u + data[i];
        }
        m->queue[m->count++] = block;
        pthread_cond_signal(&m->work);
        rc = 0;
    }
    pthread_mutex_unlock(&m->mu);
    return rc;
}
