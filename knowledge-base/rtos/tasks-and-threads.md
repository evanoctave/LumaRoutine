---
id: kb-tasks-and-threads
title: "Tasks and threads"
type: note
domain: rtos
tags: [rtos, tasks]
difficulty: 2
status: draft
prerequisites: [kb-rtos-vs-bare-metal]
next: [kb-context-switch, kb-scheduling-algorithms]
verified: false
updated: 2026-12-23
aliases: ["RTOS task", "thread"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-6-02-processes-and-threads]
---

# Tasks and threads

A thread is an independent flow of execution with its own registers and stack. An RTOS "task" is a thread: all tasks share one address space, so any task can read or corrupt any other task's data unless a memory protection unit (MPU) is configured to stop it. A Linux process, by contrast, has its own virtual address space.

Each task owns a stack and a task control block (TCB: saved stack pointer, priority, state, list links). Globals, `static` variables and the heap are shared.

```mermaid
stateDiagram-v2
    [*] --> Ready: created
    Ready --> Running: scheduler selects it
    Running --> Ready: preempted or yields
    Running --> Blocked: waits for time or event
    Blocked --> Ready: event or timeout
    Running --> Suspended: suspend call
    Suspended --> Ready: resume call
```

A task function in FreeRTOS never returns. It loops, and blocks somewhere in the loop:

```c
#include "FreeRTOS.h"
#include "task.h"

static void blink_task(void *arg)
{
    (void)arg;
    for (;;) {
        /* toggle the LED here */
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

BaseType_t blink_start(void)
{
    /* stack depth is in words (StackType_t), not bytes */
    return xTaskCreate(blink_task, "blink", 256, NULL, tskIDLE_PRIORITY + 1, NULL);
}
```

## Pitfalls

- Returning from the task function. Delete the task with `vTaskDelete(NULL)` if it must end.
- Passing the address of a local variable as `arg` when the creator's stack frame will be gone before the task reads it.
- Reading the stack size as bytes. Vanilla FreeRTOS counts words (4 bytes on Cortex-M); the ESP-IDF variant counts bytes.
- Busy-waiting in a task. It never leaves Ready or Running, so lower priorities get no CPU time.
- Ignoring the return value of task creation: it fails when the heap is too small.

## Related

- [[context-switch]]
- [[scheduling-algorithms]]
- [[stack-overflow-detection]]
- [[processes-and-threads]]
- [[posix-threads]]
- [[freertos-essentials]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.
