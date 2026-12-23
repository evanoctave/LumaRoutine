---
id: kb-gcc-warning-flags
title: "GCC warning flags"
type: note
domain: toolchain
tags: [toolchain, gcc, warnings, quality]
difficulty: 1
status: draft
prerequisites: []
next: [kb-sanitizers]
verified: false
updated: 2026-12-23
aliases: ["compiler warnings", "-Wall -Wextra"]
sources: [tb-1-01-c-foundations-and-build-process, tb-1-12-defensive-c-and-coding-standards]
---

# GCC warning flags

Warnings are free static analysis: the compiler reports code that is legal but probably wrong. Turn them on from the first commit, because cleaning thousands later rarely happens. Despite the name, `-Wall` is not all warnings.

| Flag | Catches |
|---|---|
| `-Wall` | common mistakes: unused variables, some uninitialised use, format errors |
| `-Wextra` | unused parameters, signed/unsigned comparison, missing initialisers |
| `-Wpedantic` | use of extensions beyond the `-std=` standard |
| `-Werror` | make every warning fail the build |
| `-Wshadow` | inner name hides outer one |
| `-Wconversion` | implicit conversions that may change a value |
| `-Wsign-conversion` | signed/unsigned conversions (part of `-Wconversion` for C) |
| `-Wstrict-prototypes` | `f()` declared without a parameter list (C) |
| `-Wdouble-promotion` | `float` silently computed as `double` (costly on a single-precision FPU) |
| `-Wundef` | undefined macro used in `#if` |
| `-Wswitch-enum` | enumerator not named in a `switch` |
| `-Wcast-align` | pointer cast that raises alignment requirements (use `-Wcast-align=strict` to force it) |
| `-Wformat=2` | stricter format-string checks |
| `-Wvla` | variable-length arrays |

```c
#include <stdint.h>

uint8_t low_byte(uint32_t x)
{
    return (uint8_t)x;      /* cast states intent; without it -Wconversion warns */
}
```

Silence one warning in one place, with a reason:

```c
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter" /* signature fixed by callback API */
void on_event(void *ctx) { }
#pragma GCC diagnostic pop
```

Add `-fanalyzer` (GCC 10 and later, mainly for C) for path-sensitive checks.

## Pitfalls

- Casting just to quiet a warning can hide the real truncation.
- Some warnings need optimisation: uninitialised-variable analysis is weaker at `-O0`.
- `-Werror` in a published library breaks users on newer compilers; enable it in your own CI.
- Silencing vendor headers globally. Include them with `-isystem` instead of `-I`.

## Related

- [[sheet-gcc-flags]]
- [[static-analysis-tools]]
- [[integer-promotion]]
- [[undefined-behavior]]
- [[sanitizers]]
- [[misra-c-overview]]
