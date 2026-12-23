---
id: kb-memory-management-in-rtos
title: "Memory management in an RTOS"
type: note
domain: rtos
tags: [rtos, memory, heap]
difficulty: 3
status: draft
prerequisites: [kb-malloc-free-rules, kb-freertos-essentials]
next: [kb-memory-pools]
verified: false
updated: 2026-12-23
aliases: ["heap_4", "static allocation"]
sources: [tb-4-17-rtos-fundamentals-and-freertos]
---

# Memory management in an RTOS

RTOS memory is task stacks, kernel objects and application buffers. It can be allocated **statically** (sized at link time, cannot fail at run time) or from a **heap** at run time (flexible, can fail or fragment).

FreeRTOS kernel objects created with the `...Create` calls come from `pvPortMalloc`, implemented by one file you choose from `portable/MemMang/`:

| File | Frees? | Behaviour |
|---|---|---|
| `heap_1.c` | no | bump allocation; deterministic |
| `heap_2.c` | yes | best fit, no merging of adjacent free blocks; legacy |
| `heap_3.c` | yes | wraps the C library `malloc`/`free` with the scheduler suspended |
| `heap_4.c` | yes | first fit, merges adjacent free blocks |
| `heap_5.c` | yes | `heap_4` across several separate RAM regions |

With `configSUPPORT_STATIC_ALLOCATION`, the `...CreateStatic` calls take your buffers, and every byte appears in the map file:

```c
#include "FreeRTOS.h"
#include "task.h"

static StackType_t stack[256];
static StaticTask_t tcb;

static void worker(void *arg)
{
    (void)arg;
    for (;;) { vTaskDelay(1); }
}

TaskHandle_t worker_start(void)
{
    return xTaskCreateStatic(worker, "worker", 256, NULL, 1, stack, &tcb);
}
```

Static allocation also requires callbacks that supply the idle (and timer) task memory, unless the kernel-provided ones are enabled. Diagnose a heap with `xPortGetFreeHeapSize` and `xPortGetMinimumEverFreeHeapSize` (not offered by every heap file), and `configUSE_MALLOC_FAILED_HOOK`.

For run-time buffers, fixed-size block pools give constant-time allocation and no external fragmentation.

## Pitfalls

- Mixing `malloc` and `pvPortMalloc`: two heaps, and the C one may not be thread-safe.
- Allocating from an ISR.
- Creating and deleting tasks repeatedly. A self-deleted task's memory is freed by the idle task, which must get CPU time.
- Reading free bytes as usable: fragmentation can fail a smaller request.

## Related

- [[memory-pools]]
- [[stack-overflow-detection]]
- [[malloc-free-rules]]
- [[map-files]]
- [[sections-text-data-bss]]
- [[freertos-essentials]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.
