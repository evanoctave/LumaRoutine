---
id: kb-compiler-attributes
title: "Compiler attributes"
type: note
domain: toolchain
tags: [toolchain, gcc, clang, attributes]
difficulty: 3
status: draft
prerequisites: [kb-compilation-pipeline]
next: [kb-linker-scripts]
verified: false
updated: 2026-12-23
aliases: ["__attribute__", "GCC attributes"]
sources: [tb-4-02-bare-metal-programming-and-startup, tb-1-08-preprocessor-linkage-and-qualifiers]
---

# Compiler attributes

Attributes are annotations that tell GCC and Clang something the language cannot: placement, alignment, linkage behaviour or facts for diagnostics. `__attribute__((...))` is an extension; C23 and C++11 add a standard double-square-bracket syntax.

| Attribute | Effect |
|---|---|
| `section("name")` | put the object or function in that section |
| `aligned(n)` | at least `n`-byte alignment |
| `packed` | remove padding |
| `weak`, `alias("f")` | overridable definition, second name |
| `used` | emit even if apparently unreferenced |
| `unused` | do not warn |
| `noreturn` | never returns (C11: `_Noreturn`) |
| `format(printf, m, n)` | check format arguments |
| `warn_unused_result` | warn if the return value is ignored |
| `always_inline`, `noinline` | force or forbid inlining |
| `naked` | no prologue or epilogue (basic assembly only) |
| `interrupt` | handler entry and exit sequence on some targets; not required on Cortex-M |

```c
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>

static uint8_t dma_buf[64] __attribute__((aligned(4), used));

__attribute__((format(printf, 1, 2)))
static void log_line(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

void demo(void) { log_line("%p\n", (void *)dma_buf); }
```

## Pitfalls

- Taking the address of a `packed` member gives a misaligned pointer; dereferencing it through an ordinary pointer can fault. Cortex-M0 faults on any unaligned access.
- `used` keeps a symbol through compilation; `--gc-sections` still needs `KEEP` in the linker script.
- A `section` with no linker-script rule lands wherever the linker's orphan logic puts it.
- `naked` functions containing ordinary C are not supported.
- Unknown attributes are ignored with a warning (`-Wattributes`); do not suppress it.

## Related

- [[linker-scripts]]
- [[symbol-visibility]]
- [[struct-padding-and-alignment]]
- [[alignment-requirements]]
- [[inline-functions-c]]
- [[dma]]
