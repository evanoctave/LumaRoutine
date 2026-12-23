---
id: kb-cortex-m-exception-model
title: Cortex-M Exception Model
type: note
domain: architecture
tags: [cortex-m, exceptions, interrupts]
difficulty: 3
status: draft
prerequisites: [kb-cortex-m-registers]
next: [kb-cortex-m-stack-frames, kb-nvic]
verified: false
updated: 2026-12-23
aliases: [vector table, exception priorities]
sources: [tb-4-05-interrupts-and-exceptions, tb-3-02-arm-cortex-m-architecture]
---

# Cortex-M Exception Model

An exception is any event that makes the core stop the current code, save context and run a handler whose address it reads from the vector table. Interrupts are the exceptions raised by peripherals (IRQ, interrupt request).

| Number | Exception | Priority |
|---|---|---|
| 1 | Reset | -3 (fixed) |
| 2 | NMI (non-maskable interrupt) | -2 (fixed) |
| 3 | HardFault | -1 (fixed) |
| 4 | MemManage fault | configurable |
| 5 | BusFault | configurable |
| 6 | UsageFault | configurable |
| 11 | SVCall | configurable |
| 12 | DebugMonitor | configurable |
| 14 | PendSV | configurable |
| 15 | SysTick | configurable |
| 16 + n | External interrupt IRQn | configurable |

Numbers 4, 5, 6 and 12 do not exist on Armv6-M (Cortex-M0/M0+). The handler address for exception number N is at vector table offset $4N$; offset 0 holds the initial MSP. The table base is set by `SCB->VTOR` (where implemented).

**Priority rule: a lower number is more urgent.** An exception preempts only if its group priority is strictly lower than the current execution priority. STM32F4 has 4 priority bits (16 levels). `AIRCR.PRIGROUP` splits them into group (preemption) priority and subpriority; subpriority only orders pending exceptions. Ties are broken by the lower exception number.

```text
main     ====....                ....======
IRQ A (prio 5) ====....    ....====
IRQ B (prio 2)         ====
```

States: inactive, pending, active, active and pending. Tail-chaining runs the next pending handler without unstacking and restacking.

MemManage, BusFault and UsageFault are disabled after reset (enable bits in `SCB->SHCSR`); while disabled, those faults escalate to HardFault.

## Pitfalls

- Thinking priority 15 beats priority 0. It is the reverse.
- Leaving every IRQ at the reset priority 0, then expecting nesting.
- Not clearing the peripheral's interrupt flag, so the handler re-enters forever.
- Misspelling a handler name (`USART2_IRQhandler`): the weak default handler stays in the table and no compiler error appears.

## Related

[[nvic]] · [[cortex-m-stack-frames]] · [[interrupt-latency]] · [[isr-design-rules]] · [[hardfault-debugging]] · [[startup-code]]
