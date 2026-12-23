---
id: kb-nvic
title: "NVIC"
type: note
domain: embedded
tags: [embedded, interrupts, cortex-m]
difficulty: 3
status: draft
prerequisites: [kb-interrupts-vs-polling]
next: [kb-critical-sections]
verified: false
updated: 2026-12-23
aliases: [Nested Vectored Interrupt Controller]
sources: [tb-4-05-interrupts-and-exceptions, tb-3-02-arm-cortex-m-architecture]
---

# NVIC

The Nested Vectored Interrupt Controller (NVIC) is the Cortex-M block that enables, prioritises and dispatches interrupts, letting a more urgent one preempt a less urgent handler.

## Essentials

- **Lower number means higher urgency.** Priority 0 is the most urgent configurable level.
- Reset (-3), NMI (non-maskable interrupt, -2) and HardFault (-1) have fixed priorities above all configurable ones.
- The STM32F4 implements 4 priority bits (`__NVIC_PRIO_BITS` is 4): levels 0 to 15, stored in the **upper** bits of each 8-bit priority field.
- All configurable priorities reset to 0.
- Priority grouping splits the bits into preemption priority and subpriority. Only preemption priority causes nesting; subpriority orders pending interrupts. Equal priorities are taken lowest exception number first.

```c
#include "stm32f446xx.h"

void enable_timer_irq(void)
{
    NVIC_SetPriority(TIM2_IRQn, 5u);   /* CMSIS does the bit shift */
    NVIC_ClearPendingIRQ(TIM2_IRQn);
    NVIC_EnableIRQ(TIM2_IRQn);
}
```

An interrupt reaches the handler only if every gate is open: the peripheral's own enable bit, the NVIC enable, and the masks `PRIMASK`, `BASEPRI` and `FAULTMASK`.

Back-to-back interrupts are tail-chained, skipping the unstack and restack between them.

## Pitfalls

- Reading "priority 15" as the highest. It is the lowest.
- Writing raw values such as 5 into a priority register: the low four bits are ignored, giving priority 0. Use `NVIC_SetPriority`.
- Passing already-shifted values to `NVIC_SetPriority`.
- FreeRTOS: an ISR that calls the kernel API must have a priority numerically equal to or greater than `configMAX_SYSCALL_INTERRUPT_PRIORITY`. The default 0 violates this.
- Disabling an interrupt in the NVIC and assuming it cannot still be pending; it fires when re-enabled.
- Several sources sharing one vector (for example `EXTI15_10_IRQn`) and the handler checking only one of them.

## Related

- [[isr-design-rules]]
- [[critical-sections]]
- [[cortex-m-exception-model]]
- [[interrupt-latency]]
- [[priority-inversion]]
- [[sheet-arm-cortex-m-registers]]
