---
id: kb-static-analysis-tools
title: "Static analysis tools"
type: note
domain: debugging
tags: [debugging, static-analysis, lint]
difficulty: 2
status: draft
prerequisites: [kb-gcc-warning-flags]
next: [kb-misra-c-overview]
verified: false
updated: 2026-12-23
aliases: [linters, cppcheck, clang-tidy]
sources: [tb-1-12-defensive-c-and-coding-standards, tb-3-09-debugging-tools-and-methodology]
---

# Static analysis tools

Static analysis inspects source code without running it and reports likely defects. It covers paths your tests never execute, at the cost of false positives and of missing anything it cannot reason about. Dynamic tools ([[sanitizers]]) are the complement: few false alarms, but only on executed paths.

## The layers, cheapest first

| Tool | Invocation | Good at |
|---|---|---|
| Compiler warnings | `gcc -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror` | Types, formats, unused and uninitialized values |
| GCC analyzer | `gcc -fanalyzer -c file.c` | Path-sensitive leaks, double free, null dereference (C) |
| Cppcheck | `cppcheck --enable=warning,style,performance,portability --std=c11 src/` | Bounds, uninitialized data; no build needed |
| clang-tidy | `clang-tidy src/a.c -- -std=c11 -Iinclude` | Configurable check families: `bugprone-*`, `cert-*`, `clang-analyzer-*` |
| Clang Static Analyzer | `scan-build make` | Path-sensitive report over a whole build |
| shellcheck | `shellcheck script.sh` | Shell quoting and error handling |

clang-tidy needs the real compile flags: generate `compile_commands.json` with `cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`, then pass `-p build`.

## Something an analyzer should flag

```c
#include <stdlib.h>

int first_or_minus_one(int fail)
{
    int *p = malloc(sizeof *p);
    if (!p) return -1;
    if (fail) return -1;          /* leaks p */
    *p = 0;
    int v = *p;
    free(p);
    return v;
}
```

`gcc -fanalyzer` reports the leak of `p` on the early return. Plain `-Wall -Wextra` stays silent.

## Using it without drowning

1. Start with warnings as errors on new code.
2. On old code, record a baseline and fail only on new findings.
3. Suppress narrowly (one line, with a reason), never a whole category to silence one case.
4. Run it in [[continuous-integration]] so it cannot be skipped.

## Pitfalls

- "Zero findings" read as "no bugs". Protocol logic, timing and hardware assumptions are invisible to these tools.
- Silencing a conversion warning with a cast that keeps the truncation.
- Analyzing with host flags code that targets a 32-bit microcontroller: type sizes differ.
- Claiming MISRA compliance from a partial checker ([[misra-c-overview]]).

## Related

- [[gcc-warning-flags]]
- [[sheet-gcc-flags]]
- [[misra-c-overview]]
- [[secure-coding-in-c]]
- [[procedure-code-review-checklist]]
