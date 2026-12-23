#include "faults.h"

#include <string.h>

int faults_init(faults_t *f, fault_listener_fn listener, void *ctx)
{
    memset(f, 0, sizeof *f);
    f->listener = listener;
    f->ctx = ctx;
    return pthread_mutex_init(&f->lock, NULL) == 0 ? 0 : -1;
}

bool faults_set(faults_t *f, fault_code_t code, bool active)
{
    fault_event_t ev;
    uint32_t bit = 1u << (unsigned)code;

    pthread_mutex_lock(&f->lock);
    if (((f->active & bit) != 0u) == active) {
        pthread_mutex_unlock(&f->lock);
        return false;
    }
    f->active ^= bit;
    ev.num = ++f->transitions;
    ev.code = code;
    ev.active = active;
    pthread_mutex_unlock(&f->lock);

    if (f->listener != NULL) {
        f->listener(f->ctx, &ev);
    }
    return true;
}

uint32_t faults_active(faults_t *f)
{
    pthread_mutex_lock(&f->lock);
    uint32_t a = f->active;
    pthread_mutex_unlock(&f->lock);
    return a;
}

uint32_t faults_transitions(faults_t *f)
{
    pthread_mutex_lock(&f->lock);
    uint32_t n = f->transitions;
    pthread_mutex_unlock(&f->lock);
    return n;
}
