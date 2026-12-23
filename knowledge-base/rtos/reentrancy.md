---
id: kb-reentrancy
title: "Reentrancy"
type: note
domain: rtos
tags: [rtos, concurrency, functions]
difficulty: 3
status: draft
prerequisites: [kb-race-conditions]
next: [kb-interrupt-safe-apis]
verified: false
updated: 2026-12-23
aliases: ["reentrant function", "thread safety"]
sources: [tb-2-07-concurrency-and-multithreading, tb-4-05-interrupts-and-exceptions]
---

# Reentrancy

A function is reentrant if it can be interrupted part-way, called again (by an interrupt service routine, a signal handler, another task or itself), and both calls still finish correctly. It achieves this by working only on its arguments and locals.

| Property | Meaning |
|---|---|
| Reentrant | no shared mutable state; safe to re-enter at any instruction |
| Thread-safe | safe to call from several threads, possibly by locking inside |
| Interrupt- or async-signal-safe | safe from an ISR or signal handler; cannot wait for a lock |

Thread-safe does not imply reentrant: a function that takes a mutex deadlocks or fails if an interrupt on the same core calls it while the mutex is held.

```c
#include <stdio.h>
#include <stdint.h>

/* NOT reentrant: every caller shares one buffer */
const char *id_to_text_bad(uint32_t id)
{
    static char buf[16];
    snprintf(buf, sizeof buf, "#%lu", (unsigned long)id);
    return buf;
}

/* caller supplies the storage */
int id_to_text(uint32_t id, char *buf, size_t n)
{
    return snprintf(buf, n, "#%lu", (unsigned long)id);
}
```

The second version has no shared state of its own, but it is only as safe as `snprintf` in your C library, which is not necessarily usable from an ISR.

Checklist: no `static` or global writes; no returned pointers to internal storage; no calls to non-reentrant functions; hardware access only if the peripheral sequence tolerates re-entry.

## Pitfalls

- `strtok`, `rand`, `localtime`, `asctime`: hidden static state. Use `strtok_r`, `localtime_r` (POSIX) or keep the state yourself.
- `printf` or `malloc` inside a signal handler or ISR. POSIX lists the async-signal-safe functions in the `signal-safety(7)` manual page.
- newlib on an RTOS: its reentrancy support and malloc locks must be configured.
- A shared driver called from both `main` code and an ISR (a multi-register bus transaction).

## Related

- [[interrupt-safe-apis]]
- [[race-conditions]]
- [[isr-design-rules]]
- [[signals]]
- [[newlib-and-syscalls]]
- [[static-keyword]]

Chapter: `tb-2-07-concurrency-and-multithreading`.
