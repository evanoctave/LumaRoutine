/* Static pool instead of malloc, so the same pattern works in firmware. */
#include "movavg.h"

#include <stdbool.h>
#include <string.h>

#define MOVAVG_MAX_WINDOW 8u
#define MOVAVG_POOL 2u

struct movavg {
    int16_t hist[MOVAVG_MAX_WINDOW];
    int32_t sum;
    size_t window, count, next;
    bool in_use;
};

static struct movavg pool[MOVAVG_POOL];

struct movavg *movavg_acquire(size_t window)
{
    if (window == 0 || window > MOVAVG_MAX_WINDOW) {
        return NULL;
    }
    for (size_t i = 0; i < MOVAVG_POOL; i++) {
        if (!pool[i].in_use) {
            memset(&pool[i], 0, sizeof pool[i]);
            pool[i].window = window;
            pool[i].in_use = true;
            return &pool[i];
        }
    }
    return NULL;
}

void movavg_release(struct movavg *f)
{
    if (f != NULL) {
        f->in_use = false;
    }
}

int32_t movavg_push(struct movavg *f, int16_t sample)
{
    if (f->count == f->window) {
        f->sum -= f->hist[f->next];
    } else {
        f->count++;
    }
    f->hist[f->next] = sample;
    f->sum += sample;
    f->next = (f->next + 1u) % f->window;
    return f->sum / (int32_t)f->count;
}
