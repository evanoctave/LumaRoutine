/* Reference solution for the event-counter lab. */
#include "board.h"
#include "events.h"

/* BASEPRI threshold: masks level 5 and everything less urgent, so both writers of the
 * totals are excluded while levels 0-4 keep their latency. */
#define EVENTS_BASEPRI (EVENTS_PRIO_A << (8u - __NVIC_PRIO_BITS))
_Static_assert(EVENTS_PRIO_A < EVENTS_PRIO_B, "threshold must be the most urgent writer");

static events_snapshot_t g_totals;   /* every access is inside a critical section */

static uint32_t lock(void)
{
    uint32_t saved = __get_BASEPRI();
    __set_BASEPRI_MAX(EVENTS_BASEPRI);   /* can only make masking stricter */
    return saved;                        /* the CMSIS call is also a compiler barrier */
}

static void unlock(uint32_t saved)
{
    __set_BASEPRI(saved);
    __ISB();                             /* let a pended handler run before we continue */
}

void events_irq_init(void)
{
    NVIC_SetPriority(SysTick_IRQn, EVENTS_PRIO_A);   /* system exception: no NVIC enable */
    NVIC_SetPriority(TIM4_IRQn, EVENTS_PRIO_B);
    NVIC_ClearPendingIRQ(TIM4_IRQn);
    NVIC_EnableIRQ(TIM4_IRQn);
}

void events_record(event_source_t source, uint32_t value)
{
    uint32_t saved = lock();             /* source A can preempt source B's handler */
    g_totals.count[source]++;
    g_totals.sum += value;
    unlock(saved);
}

void events_take(events_snapshot_t *out)
{
    uint32_t saved = lock();
    *out = g_totals;
    g_totals = (events_snapshot_t){0};
    unlock(saved);
}
