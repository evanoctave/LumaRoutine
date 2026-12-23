/** @file systick.h
 *  The Cortex-M SysTick timer (Armv7-M: CSR 0xE000E010, RVR +4, CVR +8).
 */
#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

#define SYST_CSR (*(volatile uint32_t *)0xE000E010u)
#define SYST_RVR (*(volatile uint32_t *)0xE000E014u)
#define SYST_CVR (*(volatile uint32_t *)0xE000E018u)

static inline void systick_start(uint32_t reload)
{
    SYST_RVR = reload;
    SYST_CVR = 0u;
    SYST_CSR = 7u;                  /* processor clock, interrupt on, counter on */
}

static inline void systick_stop(void)
{
    SYST_CSR = 0u;
}

#endif /* SYSTICK_H */
