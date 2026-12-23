---
id: kb-interrupt-safe-apis
title: "Interrupt-safe APIs"
type: note
domain: rtos
tags: [rtos, interrupts, cortex-m]
difficulty: 3
status: draft
prerequisites: [kb-isr-design-rules, kb-nvic]
next: [kb-task-notifications-and-events]
verified: false
updated: 2026-12-23
aliases: ["FromISR", "configMAX_SYSCALL_INTERRUPT_PRIORITY"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-4-05-interrupts-and-exceptions]
---

# Interrupt-safe APIs

An interrupt-safe application programming interface (API) is one an interrupt service routine (ISR) may call. An ISR cannot block, so FreeRTOS provides separate `...FromISR` functions that never wait and that report, through an output flag, whether they woke a task of higher priority than the interrupted one.

```c
#include "FreeRTOS.h"
#include "task.h"

static TaskHandle_t rx_task;   /* set when the task is created */

void rx_isr_body(void)
{
    BaseType_t woken = pdFALSE;
    /* clear the peripheral flag first */
    vTaskNotifyGiveFromISR(rx_task, &woken);
    portYIELD_FROM_ISR(woken); /* switch on ISR exit if needed */
}
```

On Cortex-M3/M4/M7 the kernel protects its data by raising `BASEPRI` to `configMAX_SYSCALL_INTERRUPT_PRIORITY`, not by disabling all interrupts.

| ISR priority number | May call `FromISR`? | Delayed by kernel critical sections? |
|---|---|---|
| numerically below the max-syscall level (more urgent) | **no** | no |
| equal to or numerically above it | yes | yes |

The STM32F446 implements 4 priority bits (`__NVIC_PRIO_BITS` in the CMSIS header), held in the upper bits of the 8-bit priority field. `NVIC_SetPriority` takes the unshifted value 0-15; the FreeRTOS `configMAX_SYSCALL_INTERRUPT_PRIORITY` macro takes the shifted 8-bit value. Demo configurations derive it from a "library" value, for example 5, giving `5 << 4` = 0x50.

## Pitfalls

- Leaving a device interrupt at its reset priority 0, the most urgent, then calling the kernel from it. Define `configASSERT`: the port checks this.
- Calling the task-context version from an ISR.
- Forgetting the yield, adding up to a tick of latency.
- Calling the API before the handle exists: enable the interrupt after creation.
- Setting priority grouping so some bits become sub-priority; FreeRTOS expects all bits to be preemption priority.

## Related

- [[isr-design-rules]]
- [[nvic]]
- [[critical-sections]]
- [[context-switch]]
- [[reentrancy]]
- [[task-notifications-and-events]]
- [[hardfault-debugging]]

Chapters: `tb-4-17-rtos-fundamentals-and-freertos`, `tb-4-05-interrupts-and-exceptions`.
