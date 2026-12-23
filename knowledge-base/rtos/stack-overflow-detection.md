---
id: kb-stack-overflow-detection
title: "Stack overflow detection"
type: note
domain: rtos
tags: [rtos, debugging, memory]
difficulty: 3
status: draft
prerequisites: [kb-tasks-and-threads]
next: [kb-memory-management-in-rtos]
verified: false
updated: 2026-12-23
aliases: ["task stack overflow", "high water mark"]
sources: [tb-4-17-rtos-fundamentals-and-freertos]
---

# Stack overflow detection

A stack overflow is a thread using more stack than it was given, overwriting whatever lies beyond: often another task's stack or control block. The symptom appears later and elsewhere, as a HardFault or corrupted data.

| Method | How it works | Limit |
|---|---|---|
| High-water mark | stack is pre-filled with a pattern; `uxTaskGetStackHighWaterMark` reports the fewest words ever left free | only covers paths already executed |
| `configCHECK_FOR_STACK_OVERFLOW` 1 | at context switch, check the saved stack pointer is in bounds | misses a dip that recovered |
| `configCHECK_FOR_STACK_OVERFLOW` 2 | also check the pattern at the stack's end | can miss a write that skips the pattern |
| Memory protection unit (MPU) guard region | faults on the access itself | needs an MPU and setup; a huge frame can jump the guard |
| Static analysis, `-fstack-usage` | per-function frame sizes from the compiler | call graph, recursion, function pointers and ISRs need hand work |

```c
#include "FreeRTOS.h"
#include "task.h"

/* required when configCHECK_FOR_STACK_OVERFLOW > 0 */
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;              /* record it in no-init RAM if available */
    taskDISABLE_INTERRUPTS();
    for (;;) { }             /* break here, or let the watchdog reset */
}
```

Size a stack from the deepest call chain, plus the exception frame and saved registers, plus margin; then confirm with the high-water mark after exercising error paths. On Cortex-M, nested ISRs use the main stack (MSP), which these task checks do not cover.

## Pitfalls

- `printf`, large local arrays and recursion: the usual causes.
- Continuing after the hook. Memory is already corrupt; reset.
- Trusting a high-water mark taken before rare paths (error logging, deepest parser input) ran.
- Mixing units: the mark is in words on vanilla FreeRTOS, bytes on ESP-IDF.

## Related

- [[procedure-debug-stack-overflow]]
- [[stack-usage-analysis]]
- [[hardfault-debugging]]
- [[memory-corruption-symptoms]]
- [[memory-management-in-rtos]]
- [[watchdog-timers]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.
