/**
 * @file events.h
 * @brief Event counters fed by two interrupt sources and drained by the main loop.
 *
 * Do not change this file or harness.c. Implement the three functions in events.c.
 */
#ifndef LAB_EVENTS_H
#define LAB_EVENTS_H

#include <stdint.h>

typedef enum { EVENT_A = 0, EVENT_B = 1 } event_source_t;

typedef struct {
    uint32_t count[2];   /**< events per source since the previous take */
    uint64_t sum;        /**< sum of all event values since the previous take */
} events_snapshot_t;

/** NVIC priority levels (0 = most urgent, 15 = least). */
#define EVENTS_PRIO_A 5u   /**< source A: SysTick */
#define EVENTS_PRIO_B 6u   /**< source B: TIM4 interrupt (IRQ 30), pended by software */

/** Set both priorities and enable what has to be enabled in the NVIC.
 *  The harness starts and stops the SysTick counter itself. */
void events_irq_init(void);

/** Account one event. Called from both handlers and possibly from thread code. */
void events_record(event_source_t source, uint32_t value);

/** Copy the totals to @p out and reset them, as one indivisible step. */
void events_take(events_snapshot_t *out);

#endif /* LAB_EVENTS_H */
