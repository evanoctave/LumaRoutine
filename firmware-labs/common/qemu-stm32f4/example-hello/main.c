/* Smallest useful firmware: print over USART2, tick with SysTick, return a status to the test. */
#include <stdint.h>
#include "uart_console.h"

#define SYST_CSR REG32(0xE000E010u)   /* SysTick control and status  (ARMv7-M ARM B3.3) */
#define SYST_RVR REG32(0xE000E014u)   /* SysTick reload value */
#define SYST_CVR REG32(0xE000E018u)   /* SysTick current value */

static volatile uint32_t g_ticks;     /* written in the ISR, read in main: must be volatile */

void SysTick_Handler(void)            /* overrides the weak alias in startup.c */
{
    g_ticks++;
}

int main(void)
{
    console_init();
    console_puts("hello from Cortex-M4 (USART2)\n");

    SYST_RVR = 16000u - 1u;           /* 16 MHz HSI / 16000 = 1 kHz tick */
    SYST_CVR = 0u;
    SYST_CSR = (1u << 2) | (1u << 1) | (1u << 0);   /* CLKSOURCE = core clock, TICKINT, ENABLE */

    while (g_ticks < 50u) { }         /* 50 ms of simulated time */
    console_puts("ticks = ");
    console_put_u32(g_ticks);
    console_puts("\n");
    return (g_ticks >= 50u) ? 0 : 1;  /* becomes QEMU's exit status */
}
