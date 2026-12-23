/* TIM2 update interrupt at 10 Hz, cross-checked against SysTick.
 *
 * Built for QEMU netduinoplus2 by default. QEMU 8.2 does not model RCC; its core clock is
 * 168 MHz and its timers count at 1 GHz. A real NUCLEO-F446RE runs both from the 16 MHz HSI
 * after reset: build with -DSYSCLK_HZ=16000000 -DTIM_CLK_HZ=16000000 (not tried on hardware).
 */
#include <stdint.h>

#include "regs.h"
#include "uart_console.h"

#ifndef SYSCLK_HZ
#define SYSCLK_HZ 168000000u
#endif
#ifndef TIM_CLK_HZ
#define TIM_CLK_HZ 1000000000u
#endif

#define COUNT_HZ   1000000u                        /* one count per microsecond */
#define UPDATE_HZ  10u
#define TB_PSC     (TIM_CLK_HZ / COUNT_HZ - 1u)
#define TB_ARR     (COUNT_HZ / UPDATE_HZ - 1u)
#define N_UPDATES  10u
#define TOL_MS     2u

_Static_assert(TB_PSC <= 0xFFFFu, "PSC is a 16-bit register");

static volatile uint32_t g_ms;                     /* written by SysTick only */
static volatile uint32_t g_updates;                /* written by TIM2 only    */
static volatile uint32_t g_stamp[N_UPDATES];

void SysTick_Handler(void) { g_ms++; }

void TIM2_IRQHandler(void)
{
    TIM2->SR = ~TIM_SR_UIF;                        /* rc_w0: clear UIF and nothing else */
    uint32_t n = g_updates;
    if (n < N_UPDATES) {
        g_stamp[n] = g_ms;
        g_updates = n + 1u;
    }
}

static void tim2_start(uint32_t psc, uint32_t arr)
{
    RCC_APB1ENR |= RCC_APB1ENR_TIM2EN;
    (void)RCC_APB1ENR;                             /* let the clock enable take effect */
    TIM2->CR1  = 0u;
    TIM2->PSC  = psc;                              /* buffered until an update event   */
    TIM2->ARR  = arr;
    TIM2->EGR  = TIM_EGR_UG;                       /* force one, so PSC is loaded now  */
    TIM2->SR   = ~TIM_SR_UIF;                      /* UG set UIF; discard it           */
    TIM2->DIER = TIM_DIER_UIE;
    NVIC_ISER0 = 1u << TIM2_IRQN;
    TIM2->CR1  = TIM_CR1_ARPE | TIM_CR1_CEN;
}

static void systick_start_1khz(void)
{
    SYST_LOAD = SYSCLK_HZ / 1000u - 1u;
    SYST_VAL  = 0u;
    SYST_CSR  = SYST_CSR_CLKSOURCE | SYST_CSR_TICKINT | SYST_CSR_ENABLE;
}

static void wait_ms(uint32_t ms)
{
    uint32_t start = g_ms;
    while ((uint32_t)(g_ms - start) < ms) {
        /* busy-wait, not WFI: see the chapter's note on QEMU virtual time */
    }
}

static void print_kv(const char *k, uint32_t v)
{
    console_puts(k);
    console_put_u32(v);
}

int main(void)
{
    tim2_start(TB_PSC, TB_ARR);                    /* first: see the QEMU note in the chapter */
    systick_start_1khz();
    console_init();

    print_kv("assumed timer clock ", TIM_CLK_HZ);
    print_kv(" Hz -> PSC=", TB_PSC);
    print_kv(" ARR=", TB_ARR);
    console_puts("\n");

    /* Check 1: how far does CNT move in 50 ms of SysTick time? (modulo the period) */
    uint32_t c0 = TIM2->CNT;
    wait_ms(50u);
    uint32_t c1 = TIM2->CNT;
    print_kv("CNT advanced ", (c1 + (TB_ARR + 1u) - c0) % (TB_ARR + 1u));
    console_puts(" counts in 50 ms (expected about 50000)\n");

    /* Check 2: the spacing of update interrupts, in SysTick milliseconds. */
    while (g_updates < N_UPDATES && g_ms < 3000u) { }
    uint32_t bad = (g_updates < N_UPDATES) ? 1u : 0u;
    for (uint32_t i = 1u; i < g_updates; i++) {
        uint32_t d = g_stamp[i] - g_stamp[i - 1u];
        print_kv("update ", i);
        print_kv(": +", d);
        console_puts(" ms\n");
        if (d < 1000u / UPDATE_HZ - TOL_MS || d > 1000u / UPDATE_HZ + TOL_MS) {
            bad++;
        }
    }
    pwm_servo_demo();
    console_puts(bad ? "FAIL: TIM2 and SysTick disagree\n" : "PASS: TIM2 and SysTick agree\n");
    return bad ? 1 : 0;
}
