---
id: kb-alignment-requirements
title: Alignment Requirements
type: note
domain: architecture
tags: [alignment, memory, faults]
difficulty: 3
status: draft
prerequisites: []
next: [kb-struct-padding-and-alignment]
verified: false
updated: 2026-12-23
aliases: [unaligned access]
sources: [tb-1-05-structs-unions-layout-endianness, tb-3-01-computer-organization-and-data-representation]
---

# Alignment Requirements

An object is aligned when its address is a multiple of its alignment, which is usually its size for scalar types (a `uint32_t` at a multiple of 4). Hardware may fault or slow down on misaligned access, and in C, creating or using a misaligned pointer is undefined behaviour even if the hardware would cope.

| Cortex-M3/M4 access | Misaligned address |
|---|---|
| `LDR`, `STR`, `LDRH`, `STRH` to Normal memory | works, extra cycles (faults if `CCR.UNALIGN_TRP` is set) |
| `LDRD`, `STRD`, `LDM`, `STM`, `PUSH`, `POP` | UsageFault |
| `LDREX`, `STREX` | UsageFault |
| `VLDR`, `VSTR` (FPU) | UsageFault |
| Any access to Device memory | faults |

Cortex-M0/M0+ fault (HardFault) on every misaligned access.

The safe way to read a multibyte value from a byte buffer:

```c
#include <stdalign.h>
#include <stdint.h>
#include <string.h>

/* Native byte order; works at any address. */
uint32_t load_u32(const unsigned char *p)
{
    uint32_t v;
    memcpy(&v, p, sizeof v);   /* compiles to a load where legal */
    return v;
}

alignas(8) unsigned char dma_buffer[64];

_Static_assert(alignof(uint32_t) == 4, "assumed by this code");
```

To fix the byte order as well, assemble from bytes; see [[snippet-read-le-be-integers]].

## Pitfalls

- `*(uint32_t *)&rx[1]`: undefined behaviour and a violation of [[strict-aliasing]]. It may run for months until the optimiser merges two loads into `LDRD`.
- `__attribute__((packed))` structs: taking the address of a member yields a possibly misaligned pointer (GCC warns with `-Waddress-of-packed-member`).
- Casting a `char` array to a struct pointer for a task stack or memory pool without `alignas`.
- Testing only on x86-64, which tolerates most misalignment. Use `-fsanitize=alignment`.

## Related

[[struct-padding-and-alignment]] · [[undefined-behavior]] · [[memory-pools]] · [[serialization-and-byte-order]] · [[hardfault-debugging]]
