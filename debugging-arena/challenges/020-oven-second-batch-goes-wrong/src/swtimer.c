#include "swtimer.h"

#include <stddef.h>

#define REG32(addr)   (*(volatile uint32_t *)(addr))
#define SYST_CSR      REG32(0xE000E010u)
#define SYST_RVR      REG32(0xE000E014u)
#define SYST_CVR      REG32(0xE000E018u)
#define SYST_CSR_RUN  0x7u              /* ENABLE | TICKINT | CLKSOURCE (core clock) */
#define CORE_HZ       168000000u        /* core clock of the QEMU netduinoplus2 machine */

static swtimer_t        *s_head;
static volatile uint32_t s_millis;

static inline uint32_t irq_lock(void)
{
    uint32_t primask;
    __asm__ volatile ("mrs %0, primask\n cpsid i" : "=r"(primask) :: "memory");
    return primask;
}

static inline void irq_unlock(uint32_t primask)
{
    __asm__ volatile ("msr primask, %0" :: "r"(primask) : "memory");
}

__attribute__((weak)) void board_tick_hook(void)
{
}

void swtimer_init(void)
{
    s_head = NULL;
    s_millis = 0;
    SYST_RVR = CORE_HZ / 1000u - 1u;
    SYST_CVR = 0;
    SYST_CSR = SYST_CSR_RUN;
}

uint32_t swtimer_millis(void)
{
    return s_millis;
}

static void unlink_timer(swtimer_t *t)
{
    for (swtimer_t **link = &s_head; *link != NULL; link = &(*link)->next) {
        if (*link == t) {
            *link = t->next;
            break;
        }
    }
    t->next = NULL;
    t->active = false;
}

void swtimer_start(swtimer_t *t, uint32_t period_ms, swtimer_fn fn, void *ctx)
{
    uint32_t key = irq_lock();
    unlink_timer(t);
    t->period_ms = period_ms;
    t->remaining_ms = period_ms;
    t->fn = fn;
    t->ctx = ctx;
    t->active = true;
    t->next = s_head;
    s_head = t;
    irq_unlock(key);
}

void swtimer_stop(swtimer_t *t)
{
    uint32_t key = irq_lock();
    unlink_timer(t);
    irq_unlock(key);
}

void swtimer_idle(void)
{
    __asm__ volatile ("wfi" ::: "memory");
}

void swtimer_sleep_ms(uint32_t ms)
{
    uint32_t start = s_millis;
    while (s_millis - start < ms) {
        swtimer_idle();
    }
}

void SysTick_Handler(void);
void SysTick_Handler(void)
{
    s_millis++;
    board_tick_hook();

    swtimer_t *t = s_head;
    while (t != NULL) {
        swtimer_t *next = t->next;      /* the callback may stop its own timer */
        if (--t->remaining_ms == 0) {
            t->remaining_ms = t->period_ms;
            t->fn(t->ctx);
        }
        t = next;
    }
}
