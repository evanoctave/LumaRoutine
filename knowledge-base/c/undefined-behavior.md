---
id: kb-undefined-behavior
title: "Undefined behavior"
type: note
domain: c
tags: [c, undefined-behavior, safety]
difficulty: 3
status: draft
prerequisites: [kb-integer-overflow-in-c]
next: [kb-strict-aliasing]
verified: false
updated: 2026-12-23
aliases: [UB]
sources: [tb-1-07-undefined-behavior-and-integer-rules]
---

# Undefined behavior

Undefined behavior (UB) is a program action for which the C standard imposes no requirement at all. It is not "whatever the CPU does": the optimiser assumes UB never occurs and may remove checks, reorder code or produce results that contradict the source. A program that "works" at `-O0` can fail at `-O2` or after a compiler upgrade.

| Common source | Instead |
|---|---|
| signed overflow | check first ([[integer-overflow-in-c]]) |
| shift count negative or >= width | validate the count; shift unsigned types |
| read of an uninitialised automatic variable | initialise |
| null, dangling or out-of-bounds pointer access | bounds and lifetime discipline |
| forming a pointer more than one past the end | compare indices, not pointers |
| misaligned pointer conversion or access | `memcpy` |
| access through an incompatible type | [[strict-aliasing]] |
| modifying a string literal or a `const` object | copy into a writable array |
| two unsequenced modifications | [[sequence-points]] |
| data race between threads | mutex or `_Atomic` |
| falling off a non-`void` function whose value is used | return on every path |

Example of the optimiser acting on the assumption:

```c
int read_first(const int *p)
{
    int v = *p;       /* UB if p is null, so p "cannot" be null ... */
    if (p == 0)       /* ... and this test may be deleted */
        return -1;
    return v;
}
```

Detection, none of it complete:

```
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -g -fsanitize=address,undefined main.c
```

Sanitizers only report paths that actually execute, so they are only as good as the tests. On a microcontroller, keep logic portable and run it under sanitizers on the host.

## Pitfalls

- Debugging by adding a `printf` that makes the symptom vanish, then calling it fixed.
- Silencing a symptom with `volatile` or `-O0`: the defect remains.
- Believing no warning means no UB.
- Confusing it with [[implementation-defined-behavior]], which is documented and consistent for a given compiler.
- Assuming a null dereference always faults. On Cortex-M, address 0 is normally mapped (on STM32, to the boot memory alias), so a null read can return data silently.

## Related

- [[implementation-defined-behavior]]
- [[integer-overflow-in-c]]
- [[strict-aliasing]]
- [[sequence-points]]
- [[procedure-debug-segfault]]
- [[procedure-debug-hardfault]]
