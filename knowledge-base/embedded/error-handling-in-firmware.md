---
id: kb-error-handling-in-firmware
title: Error Handling in Firmware
type: note
domain: embedded
tags: [errors, faults, recovery]
difficulty: 2
status: draft
prerequisites: [kb-errno-and-error-returns]
next: [kb-error-handling-patterns]
verified: false
updated: 2026-12-23
aliases: [error codes, fault handling]
sources: [tb-4-09-watchdogs-and-fault-handling, tb-4-22-firmware-architecture-patterns]
---

# Error Handling in Firmware

Error handling in firmware is the policy for what a device does when an operation fails, with no user or operating system to clean up. Decide it per error class: detect at the lowest level, decide at the level that knows what the data is for.

## Classes

| Class | Example | Response |
|---|---|---|
| Transient | Corrupted frame, bus not acknowledging once | Bounded retry with delay |
| Persistent peripheral | Sensor absent | Reinitialize, then degraded mode and report |
| Resource | Queue full | Drop by defined policy, count it |
| Programming bug | Invalid state, assertion | Record, safe state, reset |
| Processor fault | HardFault | Capture fault registers and stacked program counter, reset |

## Status returns

```c
#include <stdint.h>

typedef enum { ERR_OK = 0, ERR_TIMEOUT, ERR_NACK, ERR_RANGE } err_t;

typedef err_t (*read_fn)(void *ctx, int16_t *out);

/* Retries only the errors that can be transient. *out is valid only on ERR_OK. */
err_t read_with_retry(read_fn read, void *ctx, int16_t *out, unsigned attempts)
{
    err_t e = ERR_RANGE;   /* returned if attempts == 0 */
    for (unsigned i = 0; i < attempts; i++) {
        e = read(ctx, out);
        if (e != ERR_TIMEOUT && e != ERR_NACK) {
            break;
        }
    }
    return e;
}
```

NACK means "not acknowledged". In GCC, `__attribute__((warn_unused_result))` flags ignored status values.

## Leave evidence

Keep error counters and the last fault record (code, program counter, reset reason, firmware version) somewhere that survives a warm reset, and provide a way to read them.

## Pitfalls

- Encoding errors in the data range (`-1` as a temperature).
- An empty default fault handler: `while (1) {}` with no watchdog is a dead device.
- Retrying non-idempotent actions (a command that moves an actuator twice).
- Printing from a fault handler through a driver that depends on interrupts.
- Using stale data after a failed read without marking its age.
- Logging the same error every millisecond, burying the first cause and wearing flash.

## Related

- [[error-handling-patterns]]
- [[errno-and-error-returns]]
- [[defensive-firmware-programming]]
- [[retry-with-backoff]]
- [[hardfault-debugging]]
- [[watchdog-timers]]
- [[reset-sources]]
