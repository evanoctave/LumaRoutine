#include "soft_timer.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    timer_fn fn;
    void *arg;
    uint32_t remaining;
    uint32_t generation;
    bool active;
} soft_timer_t;

static soft_timer_t g_timer[TIMER_MAX];
static uint32_t g_now;

void timer_init(void)
{
    for (unsigned i = 0; i < TIMER_MAX; i++) {
        g_timer[i].active = false;
        g_timer[i].generation = 1;
    }
    g_now = 0;
}

/* id = generation in the upper bits, slot number in the low byte */
static timer_id_t make_id(unsigned slot)
{
    return (g_timer[slot].generation << 8) | slot;
}

static void release(soft_timer_t *t)
{
    t->active = false;
    t->generation++;
}

timer_id_t timer_start(uint32_t ticks, timer_fn fn, void *arg)
{
    if (ticks == 0 || fn == NULL) {
        return TIMER_NONE;
    }
    for (unsigned i = 0; i < TIMER_MAX; i++) {
        if (!g_timer[i].active) {
            g_timer[i].fn = fn;
            g_timer[i].arg = arg;
            g_timer[i].remaining = ticks;
            g_timer[i].active = true;
            return make_id(i);
        }
    }
    return TIMER_NONE;
}

void timer_stop(timer_id_t id)
{
    unsigned slot = id & 0xFFu;
    if (id == TIMER_NONE || slot >= TIMER_MAX) {
        return;
    }
    if (g_timer[slot].active && make_id(slot) == id) {
        release(&g_timer[slot]);
    }
}

void timer_tick(void)
{
    struct {
        timer_fn fn;
        void *arg;
    } due[TIMER_MAX];
    unsigned n = 0;

    g_now++;

    /* One call is one millisecond of the main loop. Callbacks run in main-loop context,
     * so they may use the whole timer and motion API. */
    for (unsigned i = 0; i < TIMER_MAX; i++) {
        if (g_timer[i].active && --g_timer[i].remaining == 0) {
            due[n].fn = g_timer[i].fn;
            due[n].arg = g_timer[i].arg;
            n++;
            release(&g_timer[i]);
        }
    }
    for (unsigned k = 0; k < n; k++) {
        due[k].fn(due[k].arg);
    }
}

unsigned timer_running(void)
{
    unsigned n = 0;
    for (unsigned i = 0; i < TIMER_MAX; i++) {
        n += g_timer[i].active ? 1u : 0u;
    }
    return n;
}

uint32_t timer_now(void)
{
    return g_now;
}
