/* Shared-data races made deterministic: the interrupt is pended exactly inside the window.
 * The "unprotected" functions are DELIBERATELY WRONG; they exist to show the failure. */
#include "board.h"

static volatile uint32_t g_count;            /* shared: main and TIM2 both increment */
static volatile uint32_t g_time_lo = 0xFFFFFFFFu;
static volatile uint32_t g_time_hi;          /* 64-bit value split the way the CPU sees it */
static volatile uint32_t g_isr_mode;         /* 0: increment g_count, 1: increment g_time */

void TIM2_IRQHandler(void)
{
    if (g_isr_mode == 0u) {
        g_count++;
    } else if (++g_time_lo == 0u) {
        g_time_hi++;
    }
}

static void interrupt_arrives(void) { pend_now(TIM2_IRQn); }

static void increment_unprotected(void)      /* BUG on purpose */
{
    uint32_t tmp = g_count;                  /* LDR */
    interrupt_arrives();                     /* ISR runs here */
    g_count = tmp + 1u;                      /* STR overwrites the ISR's update */
}

static void increment_primask(void)
{
    uint32_t saved = __get_PRIMASK();
    __disable_irq();
    uint32_t tmp = g_count;
    interrupt_arrives();                     /* becomes pending, cannot be taken */
    show_u32("      inside section: TIM2 pending = ", NVIC_GetPendingIRQ(TIM2_IRQn));
    g_count = tmp + 1u;
    __set_PRIMASK(saved);                    /* restore, do not blindly enable */
    __ISB();                                 /* the pending ISR runs here */
}

static uint32_t increment_exclusive(void)    /* returns the number of attempts */
{
    uint32_t attempts = 0, value;
    do {
        value = __LDREXW(&g_count);
        if (attempts++ == 0u) {
            interrupt_arrives();             /* exception entry/return clears the monitor */
        }
    } while (__STREXW(value + 1u, &g_count) != 0u);
    return attempts;
}

static void show_time(const char *label, uint32_t hi, uint32_t lo)
{
    put_str(label); put_hex(hi); put_str(" : "); put_hex(lo); put_str("\n");
}

int main(void)
{
    NVIC_EnableIRQ(TIM2_IRQn);

    g_count = 0; increment_unprotected();
    show_u32("unprotected : 2 increments, count = ", g_count);
    int rc = (g_count == 1u) ? 0 : 1;        /* the bug must reproduce */

    g_count = 0; increment_primask();
    show_u32("PRIMASK     : 2 increments, count = ", g_count);
    rc |= (g_count == 2u) ? 0 : 1;

    g_count = 0;
    uint32_t attempts = increment_exclusive();
    show_u32("LDREX/STREX : 2 increments, count = ", g_count);
    show_u32("      store attempts = ", attempts);
    rc |= (g_count == 2u && attempts == 2u) ? 0 : 1;

    g_isr_mode = 1u;
    uint32_t lo = g_time_lo;                 /* BUG on purpose: two unprotected loads */
    interrupt_arrives();
    uint32_t hi = g_time_hi;
    show_time("torn read   : hi:lo = ", hi, lo);
    show_time("real value  : hi:lo = ", g_time_hi, g_time_lo);
    rc |= (hi == 1u && lo == 0xFFFFFFFFu) ? 0 : 1;

    g_time_lo = 0xFFFFFFFFu; g_time_hi = 0u;
    uint32_t hi1, hi2, tries = 0;
    do {                                     /* lock-free: retry if the high word moved */
        hi1 = g_time_hi;
        lo = g_time_lo;
        if (tries++ == 0u) {
            interrupt_arrives();
        }
        hi2 = g_time_hi;
    } while (hi1 != hi2);
    show_time("hi-lo-hi    : hi:lo = ", hi2, lo);
    show_u32("      read attempts = ", tries);
    rc |= (hi2 == 1u && lo == 0u && tries == 2u) ? 0 : 1;
    return rc;
}
