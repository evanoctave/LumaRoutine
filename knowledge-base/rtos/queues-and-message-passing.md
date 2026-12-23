---
id: kb-queues-and-message-passing
title: "Queues and message passing"
type: note
domain: rtos
tags: [rtos, ipc, queue]
difficulty: 2
status: draft
prerequisites: [kb-tasks-and-threads]
next: [kb-producer-consumer]
verified: false
updated: 2026-12-23
aliases: ["message queue", "mailbox"]
sources: [tb-4-17-rtos-fundamentals-and-freertos, tb-2-07-concurrency-and-multithreading]
---

# Queues and message passing

A message queue is a bounded first-in, first-out (FIFO) buffer with blocking built in: a receiver sleeps while it is empty and a sender can sleep while it is full. Passing messages moves data between tasks without sharing variables, so the queue's internal locking is the only synchronization needed.

FreeRTOS queues **copy** each item into kernel storage.

```c
#include <stdint.h>
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

typedef struct { uint32_t tick; uint16_t raw; } sample_t;

static QueueHandle_t samples; /* xQueueCreate(8, sizeof(sample_t)) */

void sample_isr_body(uint16_t raw)
{
    BaseType_t woken = pdFALSE;
    sample_t s = { (uint32_t)xTaskGetTickCountFromISR(), raw };
    (void)xQueueSendFromISR(samples, &s, &woken); /* full queue: dropped */
    portYIELD_FROM_ISR(woken);
}

void consume_one(void)
{
    sample_t s;
    if (xQueueReceive(samples, &s, portMAX_DELAY) == pdPASS) {
        /* process s here */
    }
}
```

Depth: it must absorb the worst burst, $depth \ge (r_{in} - r_{out}) \cdot t_{burst}$, rounded up with margin. If the average input rate exceeds the average output rate, no depth is enough.

For large payloads, queue a pointer to a buffer from a fixed pool and define who owns the buffer: after sending, the sender must not touch it.

## Pitfalls

- Sending a pointer to a local variable: the receiver reads a dead stack frame.
- Ignoring send failures. Count drops so overload is visible.
- A nonzero wait in an ISR: the `FromISR` calls never block and have no timeout.
- One high-rate queue item per byte. The per-item kernel overhead can swamp the CPU; use direct memory access (DMA), a ring buffer or a stream buffer.
- Two tasks each sending to the other's full queue with `portMAX_DELAY`: deadlock.

## Related

- [[producer-consumer]]
- [[ring-buffer]]
- [[event-queues]]
- [[memory-pools]]
- [[task-notifications-and-events]]
- [[interrupt-safe-apis]]
- [[backpressure]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.
