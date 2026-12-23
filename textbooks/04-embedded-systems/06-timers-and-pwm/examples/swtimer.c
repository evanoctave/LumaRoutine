#include "swtimer.h"

#include <stddef.h>

/* Walk the list, consuming `delay` as we pass nodes; equal expiry times keep start order. */
static void insert(swlist_t *l, swtimer_t *t, uint32_t delay)
{
    swtimer_t **link = &l->head;
    while (*link != NULL && (*link)->delta <= delay) {
        delay -= (*link)->delta;
        link = &(*link)->next;
    }
    t->delta = delay;
    t->next = *link;
    if (t->next != NULL) {
        t->next->delta -= delay;     /* successor is now relative to t */
    }
    *link = t;
    t->armed = true;
}

void swtimer_stop(swlist_t *l, swtimer_t *t)
{
    for (swtimer_t **link = &l->head; *link != NULL; link = &(*link)->next) {
        if (*link == t) {
            *link = t->next;
            if (t->next != NULL) {
                t->next->delta += t->delta;    /* give our share back */
            }
            break;
        }
    }
    t->armed = false;
}

void swtimer_start(swlist_t *l, swtimer_t *t, uint32_t delay, uint32_t period,
                   swtimer_fn fn, void *arg)
{
    swtimer_stop(l, t);
    t->period = period;
    t->fn = fn;
    t->arg = arg;
    insert(l, t, delay == 0u ? 1u : delay);
}

void swtimer_advance(swlist_t *l, uint32_t ticks)
{
    while (l->head != NULL && l->head->delta <= ticks) {
        swtimer_t *t = l->head;
        ticks -= t->delta;           /* list time is now exactly t's expiry instant */
        l->head = t->next;
        t->armed = false;
        if (t->period != 0u) {
            insert(l, t, t->period); /* relative to the expiry, not to "now": no drift */
        }
        t->fn(t->arg);               /* may start or stop any timer, including t */
    }
    if (l->head != NULL) {
        l->head->delta -= ticks;
    }
}
