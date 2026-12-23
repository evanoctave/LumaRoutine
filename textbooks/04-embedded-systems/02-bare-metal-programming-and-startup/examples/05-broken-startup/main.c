/* main.c - test program for exercise 6. It is correct; the defects are in broken.ld and
 * broken_startup.c. Returns the number of failed checks (QEMU's exit status). */
#include <stdint.h>
#include "uart_console.h"

uint32_t g_calibration = 1234u;             /* initialised: must read 1234 */
uint32_t g_samples[4]  = { 10u, 20u, 30u, 40u };
static volatile uint32_t g_ticks;

#define SYST_CSR (*(volatile uint32_t *)0xE000E010u)
#define SYST_RVR (*(volatile uint32_t *)0xE000E014u)
#define SYST_CVR (*(volatile uint32_t *)0xE000E018u)

void SysTick_Handler(void)
{
    g_ticks++;
}

int main(void)
{
    int failures = 0;

    console_init();
    console_puts("exercise 6: g_calibration = ");
    console_put_u32(g_calibration);
    console_puts(", g_samples[3] = ");
    console_put_u32(g_samples[3]);
    console_puts("\n");
    if (g_calibration != 1234u) { console_puts("FAIL: g_calibration\n"); failures++; }
    if (g_samples[3] != 40u)    { console_puts("FAIL: g_samples\n");     failures++; }

    SYST_RVR = 16000u - 1u;
    SYST_CVR = 0u;
    SYST_CSR = (1u << 2) | (1u << 1) | (1u << 0);
    while (g_ticks < 5u) { }
    SYST_CSR = 0u;
    console_puts("5 SysTick interrupts counted\n");

    console_puts(failures == 0 ? "PASS\n" : "FAIL\n");
    return failures;
}
