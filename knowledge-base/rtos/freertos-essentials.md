---
id: kb-freertos-essentials
title: "FreeRTOS essentials"
type: note
domain: rtos
tags: [rtos, freertos]
difficulty: 2
status: draft
prerequisites: [kb-tasks-and-threads]
next: [kb-queues-and-message-passing, kb-task-notifications-and-events]
verified: false
updated: 2026-12-23
aliases: ["FreeRTOSConfig.h", "FreeRTOS API"]
sources: [tb-4-17-rtos-fundamentals-and-freertos]
---

# FreeRTOS essentials

FreeRTOS is a small, MIT-licensed RTOS kernel: tasks, a preemptive priority scheduler, queues, semaphores, mutexes, notifications, event groups, stream buffers and software timers. It is configured at compile time by a header you write, `FreeRTOSConfig.h`. Documentation is at https://www.freertos.org.

| Need | Call |
|---|---|
| Start a task, start the kernel | `xTaskCreate` / `xTaskCreateStatic`, `vTaskStartScheduler` |
| Sleep | `vTaskDelay`, `vTaskDelayUntil` |
| Pass data | `xQueueCreate`, `xQueueSend`, `xQueueReceive` |
| Lock | `xSemaphoreCreateMutex`, `xSemaphoreTake`, `xSemaphoreGive` |
| Wake one task cheaply | `xTaskNotifyGive`, `ulTaskNotifyTake` |
| From an interrupt | the `...FromISR` variants, `portYIELD_FROM_ISR` |

| Naming prefix | Meaning |
|---|---|
| `v` / `x` / `ux` | returns void / `BaseType_t` or other type / unsigned base type |
| `pd` | constant or macro from `projdefs.h` (`pdPASS`, `pdMS_TO_TICKS`) |
| `config` / `port` | application setting / port-specific |

Settings to decide deliberately: `configUSE_PREEMPTION`, `configTICK_RATE_HZ`, `configMAX_PRIORITIES`, `configMINIMAL_STACK_SIZE`, `configTOTAL_HEAP_SIZE`, `configCHECK_FOR_STACK_OVERFLOW`, `configASSERT`, `configMAX_SYSCALL_INTERRUPT_PRIORITY`.

Cortex-M ports need the SVC, PendSV and SysTick exception vectors routed to the kernel's handlers. If SysTick also drives a vendor hardware abstraction layer (HAL) time base, move the HAL to another timer.

## Pitfalls

- Running without `configASSERT` during development: many misconfigurations then fail silently.
- `vTaskStartScheduler` returns only if it could not start, typically for lack of heap.
- Blocking in the idle hook.
- Assuming ESP-IDF behaves identically: it runs a modified, dual-core-capable FreeRTOS, with stack sizes in bytes.
- Confusing task priority (higher number wins) with NVIC priority (lower number wins).

## Related

- [[tasks-and-threads]]
- [[queues-and-message-passing]]
- [[task-notifications-and-events]]
- [[software-timers]]
- [[interrupt-safe-apis]]
- [[memory-management-in-rtos]]
- [[stack-overflow-detection]]

Chapter: `tb-4-17-rtos-fundamentals-and-freertos`.
