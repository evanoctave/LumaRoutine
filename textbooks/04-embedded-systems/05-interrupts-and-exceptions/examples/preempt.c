/* Priorities made visible. Three software-pended interrupts write a trace; the order of the
 * characters shows whether a handler was preempted, tail-chained or held off. */
#include "board.h"

#define IRQ_A TIM2_IRQn   /* 28 */
#define IRQ_B TIM3_IRQn   /* 29 */
#define IRQ_C TIM4_IRQn   /* 30 */

static char g_trace[64];
static volatile uint32_t g_len;
static volatile int32_t g_a_pends = -1;      /* IRQ that handler A pends while running */
static volatile uint32_t g_sp_a, g_sp_b;

static void trace(char c)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();                          /* several priorities append here */
    if (g_len < sizeof g_trace - 1u) {
        g_trace[g_len++] = c;
        g_trace[g_len] = '\0';
    }
    __set_PRIMASK(mask);
}

void TIM2_IRQHandler(void)
{
    g_sp_a = __get_MSP();
    trace('A');
    if (g_a_pends >= 0) {
        pend_now((IRQn_Type)g_a_pends);
    }
    trace('a');
}

void TIM3_IRQHandler(void) { g_sp_b = __get_MSP(); trace('B'); trace('b'); }
void TIM4_IRQHandler(void) { trace('C'); trace('c'); }

static int expect(const char *what, const char *want)
{
    uint32_t i = 0;
    while (want[i] != '\0' && want[i] == g_trace[i]) {
        i++;
    }
    int ok = want[i] == '\0' && g_trace[i] == '\0';
    put_str(ok ? "ok   " : "FAIL "); put_str(g_trace); put_str("  "); put_str(what); put_str("\n");
    g_len = 0;
    g_trace[0] = '\0';
    return ok ? 0 : 1;
}

/* Pend both while every configurable exception is masked, then let the NVIC choose. */
static void pend_both(IRQn_Type x, IRQn_Type y)
{
    __disable_irq();
    NVIC_SetPendingIRQ(x);
    NVIC_SetPendingIRQ(y);
    __enable_irq();
    __ISB();
}

int main(void)
{
    int rc = 0;
    NVIC_EnableIRQ(IRQ_A);
    NVIC_EnableIRQ(IRQ_B);
    NVIC_EnableIRQ(IRQ_C);

    NVIC->IP[IRQ_C] = 0xFFu;
    show_hex("wrote 0xFF to a priority byte, read back ", NVIC->IP[IRQ_C]);
    put_str("(an STM32F4 keeps only the top 4 bits and reads 0xF0)\n\n");

    NVIC_SetPriority(IRQ_A, 8u);
    NVIC_SetPriority(IRQ_B, 4u);
    g_a_pends = IRQ_B;
    pend_now(IRQ_A);
    rc |= expect("A=8 pends B=4: B preempts A", "ABba");
    show_u32("     stack bytes between the two handler bodies: ", g_sp_a - g_sp_b);

    NVIC_SetPriority(IRQ_B, 8u);
    pend_now(IRQ_A);
    rc |= expect("A=8 pends B=8: equal priority never preempts", "AaBb");

    NVIC_SetPriority(IRQ_B, 12u);
    pend_now(IRQ_A);
    rc |= expect("A=8 pends B=12: B waits, then tail-chains", "AaBb");

    /* Priority grouping: with PRIGROUP=5 the top 2 of the 4 bits decide preemption. */
    NVIC_SetPriorityGrouping(5u);
    NVIC_SetPriority(IRQ_A, NVIC_EncodePriority(5u, 2u, 3u));
    NVIC_SetPriority(IRQ_B, NVIC_EncodePriority(5u, 2u, 0u));
    pend_now(IRQ_A);
    rc |= expect("group 2.3 pends group 2.0: same group, no preemption", "AaBb");
    g_a_pends = -1;
    pend_both(IRQ_A, IRQ_B);
    rc |= expect("both pending, same group: lower sub-priority first", "BbAa");

    NVIC_SetPriority(IRQ_A, NVIC_EncodePriority(5u, 2u, 0u));
    pend_both(IRQ_B, IRQ_A);
    rc |= expect("both pending, identical priority: lower IRQ number first", "AaBb");

    NVIC_SetPriorityGrouping(0u);
    NVIC_SetPriority(IRQ_B, 8u);
    NVIC_SetPriority(IRQ_C, 2u);
    __set_BASEPRI(4u << (8u - __NVIC_PRIO_BITS));  /* block priority 4 and less urgent */
    pend_now(IRQ_B);
    pend_now(IRQ_C);
    trace('|');
    __set_BASEPRI(0u);
    __ISB();
    rc |= expect("BASEPRI=4: C(2) runs at once, B(8) only after '|' when unmasked", "Cc|Bb");

    return rc;
}
