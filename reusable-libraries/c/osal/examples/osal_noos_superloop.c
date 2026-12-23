/**
 * @file osal_noos_superloop.c
 * @brief The no-OS port in its natural habitat - a super-loop woken by interrupts - run on the
 *        host with a simulated timer interrupt so that the output is the same on every run.
 *
 * On a microcontroller the four hooks below would mask interrupts, read a tick counter that a
 * timer interrupt increments, and execute "wait for interrupt". Here "idle" plays the role of
 * the hardware: each call lets one millisecond pass and runs whatever handler is due.
 *
 * Run: ./build/osal_noos_superloop
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "eos/osal.h"

enum { BUTTON_PERIOD_MS = 7, POLL_TIMEOUT_MS = 5, RUN_TIME_MS = 40 };

static uint32_t g_tick_ms;
static bool g_irq_enabled = true;
static eos_osal_sem_t g_button_events; /* given by the "button interrupt", taken by main */

/* Stand-in for a GPIO interrupt handler: record the event and return at once. Everything slow
 * (printing, here) happens later in the main loop. */
static void button_isr(void)
{
    (void)eos_osal_sem_give(&g_button_events);
}

uint32_t eos_osal_noos_irq_save(void)
{
    const uint32_t previous = g_irq_enabled ? 1u : 0u;
    g_irq_enabled = false;
    return previous;
}

void eos_osal_noos_irq_restore(uint32_t state)
{
    g_irq_enabled = (state != 0u);
}

uint32_t eos_osal_noos_tick_ms(void)
{
    return g_tick_ms;
}

void eos_osal_noos_idle(void)
{
    g_tick_ms++; /* the timer interrupt */
    if ((g_tick_ms % BUTTON_PERIOD_MS) == 0u) {
        button_isr(); /* the button interrupt */
    }
}

int main(void)
{
    unsigned presses = 0;
    unsigned timeouts = 0;

    if (eos_osal_sem_init(&g_button_events, 0, 8) != EOS_OK) {
        return 1;
    }
    const uint32_t start_ms = eos_osal_now_ms();
    while (eos_osal_elapsed_ms(start_ms) < RUN_TIME_MS) {
        /* Sleep (poll) until a button event arrives, but never longer than POLL_TIMEOUT_MS,
         * so that periodic housekeeping still runs when nothing happens. */
        if (eos_osal_sem_take(&g_button_events, POLL_TIMEOUT_MS) == EOS_OK) {
            presses++;
            printf("t=%2lu ms  button event %u\n", (unsigned long)eos_osal_now_ms(), presses);
        } else {
            timeouts++;
            printf("t=%2lu ms  nothing for %d ms: housekeeping\n",
                   (unsigned long)eos_osal_now_ms(), POLL_TIMEOUT_MS);
        }
    }
    printf("%u button events, %u timeouts in %lu ms\n", presses, timeouts,
           (unsigned long)eos_osal_elapsed_ms(start_ms));
    return 0;
}
