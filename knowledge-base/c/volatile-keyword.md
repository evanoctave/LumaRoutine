---
id: kb-volatile-keyword
title: "The volatile keyword"
type: note
domain: c
tags: [volatile, embedded, interrupts, qualifiers]
difficulty: 3
status: draft
prerequisites: [kb-const-correctness]
next: [kb-memory-mapped-io]
verified: false
updated: 2026-12-23
aliases: [volatile]
sources: [tb-1-08-preprocessor-linkage-and-qualifiers, tb-4-03-memory-mapped-io-and-registers]
---

# The volatile keyword

`volatile` tells the compiler that an object can change, or an access can have an effect, in ways it cannot see. Every read and write written in the source must then be performed, in program order relative to other volatile accesses; the compiler may not cache the value in a register, merge two writes or delete a "useless" read. It guarantees nothing else.

Legitimate uses:

- memory-mapped peripheral registers;
- variables shared between an interrupt service routine (ISR) and the main loop;
- `volatile sig_atomic_t` flags set by a signal handler;
- non-volatile locals modified between `setjmp` and `longjmp` that must keep their value.

```c
#include <stdbool.h>
#include <stdint.h>

/* The pointed-to register is volatile; the pointer itself is not. */
bool wait_for_bits(const volatile uint32_t *reg, uint32_t mask, uint32_t tries)
{
    while (tries--) {
        if ((*reg & mask) == mask) {   /* fresh load every iteration */
            return true;
        }
    }
    return false;                      /* bounded: hardware can fail */
}
```

Without `volatile`, an optimising compiler may load the value once, so a polling loop never sees the change.

| Property | `volatile` | `_Atomic` / critical section |
|---|---|---|
| Access not optimised away | yes | not the purpose |
| Read-modify-write is indivisible | **no** | yes |
| Orders surrounding ordinary accesses | **no** | yes, with suitable ordering |
| Safe between threads | **no** | yes |

## Pitfalls

- `flags |= BIT;` on a volatile object is a load, a modify and a store. An interrupt between them loses its update.
- Filling an ordinary buffer and then setting a volatile "ready" flag: the compiler may move buffer writes past the flag. Use atomics or a compiler and memory barrier.
- A 64-bit variable on a 32-bit core is read in two halves and can tear.
- `uint32_t * volatile p` makes the *pointer* volatile. For a register you want `volatile uint32_t *p`.
- Adding `volatile` to make a bug disappear. It changes timing and code layout and can hide a data race or undefined behavior.
- With a data cache or direct memory access (DMA), `volatile` does not clean or invalidate anything; cache maintenance is separate.

## Related

- [[memory-mapped-io]] — registers as volatile objects
- [[register-access-patterns]] — safe read-modify-write
- [[isr-design-rules]] — sharing data with interrupts
- [[critical-sections]] — making an update indivisible
- [[atomic-operations-and-barriers]] — ordering and atomicity
- [[optimization-levels]] — why the bug appears only when optimised
