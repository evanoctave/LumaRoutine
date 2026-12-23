---
id: kb-optimization-levels
title: "Optimization levels"
type: note
domain: toolchain
tags: [toolchain, gcc, optimization, debugging]
difficulty: 2
status: draft
prerequisites: [kb-compilation-pipeline]
next: [kb-link-time-optimization]
verified: false
updated: 2026-12-23
aliases: ["-O2", "-Os", "-Og"]
sources: [tb-3-06-compiler-internals, tb-4-24-firmware-optimization]
---

# Optimization levels

The `-O` options choose how hard the compiler transforms your code. It may reorder, merge and delete anything whose removal a correct program cannot observe (the "as-if" rule). Programs with undefined behaviour are not covered, which is why bugs "appear with `-O2`".

| Flag | Intent | Use |
|---|---|---|
| `-O0` | no optimisation (default) | simplest stepping; large and slow code |
| `-Og` | optimise without hurting debugging much | development builds |
| `-O1` | basic optimisation | |
| `-O2` | strong optimisation without large size trade-offs | release |
| `-O3` | more inlining and vectorisation | measure; can be bigger and not faster |
| `-Os` | optimise for size | flash-constrained firmware |
| `-Ofast` | `-O3` plus `-ffast-math` and friends | breaks IEEE floating-point rules |

Add `-g` at any level: debug information does not change the generated code.

The classic bare-metal failure is a flag changed by an interrupt handler:

```c
#include <stdbool.h>

static volatile bool done;   /* without volatile the loop may never re-read it */

void isr(void) { done = true; }

void wait_done(void)
{
    while (!done) { }
}
```

`volatile` forces the accesses; it does not provide atomicity or ordering against non-volatile data.

## Pitfalls

- Software delay loops vanish or change duration with the level. Use a hardware timer.
- Lowering the level to "fix" a bug hides it. Look for undefined behaviour, a missing `volatile`, a data race or a stack overflow.
- Shipping a level you never tested: run the test suite on the release flags.
- `-ffast-math` lets the compiler assume there are no NaNs or infinities, so checks such as `isnan` can be optimised away.
- `<optimized out>` in the debugger means the value no longer exists in one place; inspect registers and disassembly or recompile that file with `-Og`.

## Related

- [[undefined-behavior]]
- [[volatile-keyword]]
- [[strict-aliasing]]
- [[link-time-optimization]]
- [[compiler-attributes]]
- [[heisenbugs]]
