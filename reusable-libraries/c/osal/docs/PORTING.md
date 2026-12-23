---
id: lib-osal-porting
title: "Porting eos_osal to FreeRTOS, Zephyr and bare-metal Cortex-M"
type: doc
domain: rtos
tags: [osal, freertos, zephyr, porting, cortex-m]
updated: 2026-12-23
---

# Porting eos_osal

**Status of this document:** the FreeRTOS and Zephyr sections are a design guide written from
knowledge of those APIs. No such port exists here and none of those calls were compiled. Check
every signature and configuration option against the documentation of the version you use
(`www.freertos.org`, `docs.zephyrproject.org`). Only the bare-metal hook example at the end was
compiled.

## What a port must provide

1. A header `eos/osal_port_<name>.h` defining `struct eos_osal_mutex`, `struct eos_osal_sem`,
   `struct eos_osal_thread` and the type `eos_osal_critical_t`.
2. A new `EOS_OSAL_PORT_<NAME>` branch in `eos/osal.h`.
3. A source file implementing every function declared in `eos/osal.h`, with the documented
   status codes. `tests/test_osal.c` is the acceptance test to adapt.

The hard parts are not the happy path. They are the places where the kernel's behaviour differs
from the contract: relocking, giving a full semaphore, joining, time conversion and interrupts.

## FreeRTOS

Static creation (`configSUPPORT_STATIC_ALLOCATION 1`) matches the caller-owned model: put a
`StaticSemaphore_t` or `StaticTask_t` next to the handle inside the port struct.

| eos_osal | FreeRTOS | Watch out for |
|---|---|---|
| `mutex_init` | `xSemaphoreCreateMutexStatic` | needs `configUSE_MUTEXES`; has priority inheritance |
| `mutex_destroy` | `vSemaphoreDelete` | check for a holder first and return `EOS_ERR_BUSY` |
| `mutex_lock` | `xSemaphoreTake(h, portMAX_DELAY)` | not recursive: a relock hangs. Compare `xSemaphoreGetMutexHolder` with `xTaskGetCurrentTaskHandle` and return `EOS_ERR_STATE` |
| `mutex_trylock` | `xSemaphoreTake(h, 0)` | `pdFALSE` -> `EOS_ERR_BUSY` |
| `mutex_unlock` | `xSemaphoreGive` | check the holder first -> `EOS_ERR_STATE` |
| `sem_init` | `xSemaphoreCreateCountingStatic(max, initial, buf)` | needs `configUSE_COUNTING_SEMAPHORES`; note the argument order |
| `sem_give` (task) | `xSemaphoreGive` | `pdFALSE` -> `EOS_ERR_OVERFLOW` |
| `sem_give` (ISR) | `xSemaphoreGiveFromISR(h, &woken)`, then `portYIELD_FROM_ISR(woken)` | forgetting the yield delays the woken task until the next tick |
| `sem_take` | `xSemaphoreTake(h, ticks)` | ISR with `NO_WAIT`: `xSemaphoreTakeFromISR` |
| `sem_count` | `uxSemaphoreGetCount` | |
| `thread_create` | `xTaskCreateStatic` | stack depth is in `StackType_t` words, not bytes; higher number = more urgent |
| `thread_join` | none; build it (below) | |
| `yield` | `taskYIELD()` | only yields to equal or higher priority |
| `sleep_ms` | `vTaskDelay(ticks)` | round up (below) |
| `now_ms` | `xTaskGetTickCount` | see "Time" |
| `critical_enter` / `exit` | `taskENTER_CRITICAL` / `taskEXIT_CRITICAL` (tasks); the `_FROM_ISR` pair in ISRs, which returns the token | on Cortex-M this masks only interrupts at or below `configMAX_SYSCALL_INTERRUPT_PRIORITY` |

**One function, two contexts.** `sem_give` must pick the right variant. Cortex-M FreeRTOS ports
offer `xPortIsInsideInterrupt()`. An ISR that calls any `FromISR` function must also have a
priority numerically at or above `configMAX_SYSCALL_INTERRUPT_PRIORITY`, or the kernel's data
can be corrupted.

**Join.** A FreeRTOS task function must never return. The port's trampoline calls the user
entry, gives a "done" semaphore stored in the thread struct, then calls `vTaskSuspend(NULL)`.
`join` takes that semaphore and only then calls `vTaskDelete(handle)`. Deleting from the joiner
matters with static allocation: if the task deleted itself after signalling, the joiner could
reuse its stack while it was still running. (Multi-core builds need more care.)

**Timeouts.** Convert with rounding up, in 64 bits:
`ticks = (ms * (uint64_t)configTICK_RATE_HZ + 999) / 1000`. `pdMS_TO_TICKS` rounds down, which
can turn a 1 ms timeout into no wait at all. Map `EOS_OSAL_WAIT_FOREVER` to `portMAX_DELAY`
(with `INCLUDE_vTaskSuspend 1`), and split or clamp finite waits so that one never equals
`portMAX_DELAY` by accident.

**Time.** `eos_osal_now_ms` must wrap at 2^32 ms. With `configTICK_RATE_HZ == 1000` and a 32-bit
tick, the tick count already is that. At another rate, `ticks * 1000 / rate` jumps when the
tick counter wraps and breaks `elapsed_ms`; accumulate tick differences into your own
millisecond counter instead.

**Priority.** Scale 0..31 onto `0 .. configMAX_PRIORITIES - 1`. Priority 0 is shared with the
idle task.

## Zephyr

| eos_osal | Zephyr | Watch out for |
|---|---|---|
| `mutex_init` | `k_mutex_init` | |
| `mutex_destroy` | none | objects are caller memory |
| `mutex_lock` | `k_mutex_lock(&m, K_FOREVER)` | **recursive**: a relock succeeds. Track the owner and return `EOS_ERR_STATE` |
| `mutex_trylock` | `k_mutex_lock(&m, K_NO_WAIT)` | `-EBUSY` -> `EOS_ERR_BUSY`; the owner must get `EOS_ERR_BUSY` too |
| `mutex_unlock` | `k_mutex_unlock` | `-EPERM` / `-EINVAL` -> `EOS_ERR_STATE`; not for ISRs |
| `sem_init` | `k_sem_init(&s, initial, limit)` | |
| `sem_give` | `k_sem_give` (ISR-safe) | returns nothing and ignores a give at the limit: compare `k_sem_count_get` with the limit under `irq_lock` to report `EOS_ERR_OVERFLOW` |
| `sem_take` | `k_sem_take(&s, K_MSEC(ms))` | `-EBUSY` (no wait) and `-EAGAIN` (timed out) -> `EOS_ERR_TIMEOUT`; ISRs only with `K_NO_WAIT` |
| `sem_count` | `k_sem_count_get` | |
| `thread_create` | `k_thread_create` | stacks must be declared with `K_THREAD_STACK_DEFINE` (or the array form): the size hint can only choose from a pool you define. Entry takes three `void *`: use a trampoline |
| thread name | `k_thread_name_set` | needs `CONFIG_THREAD_NAME`; keep your own pointer too |
| `thread_join` | `k_thread_join(&t, K_FOREVER)` | `-EDEADLK` -> `EOS_ERR_STATE` |
| `yield` | `k_yield` | |
| `sleep_ms` | `k_msleep` | takes `int32_t`: loop for longer sleeps |
| `now_ms` | `k_uptime_get_32` | already milliseconds modulo 2^32 |
| `critical_enter` / `exit` | `key = irq_lock()` / `irq_unlock(key)` | on multi-core use a `k_spinlock` |

**Priority direction is reversed** in Zephyr: a lower number is more urgent, and negative values
are cooperative threads. For preemptible threads, map 31 to 0 and 0 to the lowest application
priority, `CONFIG_NUM_PREEMPT_PRIORITIES - 1`.

## Bare-metal Cortex-M: the four hooks of the no-OS port

```c
#include "stm32f446xx.h" /* CMSIS device header, see third_party/cmsis */
#include "eos/osal.h"

static volatile uint32_t tick_ms;

void SysTick_Handler(void) { tick_ms++; }

uint32_t eos_osal_noos_irq_save(void)
{
    const uint32_t primask = __get_PRIMASK(); /* remember whether already masked */
    __disable_irq();
    return primask;
}

void eos_osal_noos_irq_restore(uint32_t state) { __set_PRIMASK(state); }

uint32_t eos_osal_noos_tick_ms(void) { return tick_ms; } /* one aligned load: atomic */

void eos_osal_noos_idle(void) { __WFI(); }

void board_tick_start(void) /* call once from main */
{
    SystemCoreClockUpdate();
    (void)SysTick_Config(SystemCoreClock / 1000u);
}
```

This compiled (not linked, not run) on 2026-12-23 with arm-none-eabi-gcc 13.2.1,
`-mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror`, against the vendored
CMSIS headers.

Pitfalls:

* **Restore, do not enable.** `__enable_irq()` in `irq_restore` would unmask inside a nested
  section.
* **The `wfi` race.** An interrupt can arrive after the semaphore was found empty and before
  `wfi`; the CPU then sleeps until the next interrupt. With a 1 kHz tick that costs at most
  about 1 ms. Without a periodic interrupt the wait could sleep indefinitely.
* **Timeouts stop if the tick cannot run**: waiting inside a critical section, or inside an
  interrupt handler whose priority blocks SysTick, never times out.
* The CMSIS header must be on the include path and `SystemCoreClockUpdate` comes from the
  device's `system_*.c` file; neither is part of this library.
