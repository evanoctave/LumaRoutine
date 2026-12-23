---
id: kb-implementation-defined-behavior
title: "Implementation-defined and unspecified behavior"
type: note
domain: c
tags: [c, portability]
difficulty: 2
status: draft
prerequisites: [kb-fixed-width-integers]
next: [kb-c-standard-versions]
verified: false
updated: 2026-12-23
aliases: [implementation-defined, unspecified behavior]
sources: [tb-1-07-undefined-behavior-and-integer-rules]
---

# Implementation-defined and unspecified behavior

Implementation-defined behavior is a choice the C standard leaves to the compiler and platform, which must **document** it and apply it consistently. It is legal to rely on it, but the code is then tied to that platform. It differs from two neighbours:

| Category | Meaning | Example |
|---|---|---|
| implementation-defined | documented choice | `sizeof(long)` |
| unspecified | one of several allowed outcomes, need not be documented or consistent | order in which function arguments are evaluated |
| undefined | no requirement at all | signed overflow ([[undefined-behavior]]) |

Choices that bite in embedded work:

| Item | Typical variation |
|---|---|
| plain `char` signedness | unsigned in the Arm ABI for 32-bit targets; signed on x86 and Apple arm64 |
| `>>` of a negative value | GCC and Clang: arithmetic shift |
| out-of-range conversion to a signed type | GCC: reduced modulo $2^N$ |
| size of an `enum` type | `int` on many hosts; may be smaller with `-fshort-enums`, which some Arm bare-metal toolchains use by default |
| [[bit-fields]] order and packing | set by the ABI |
| [[endianness]] and [[struct-padding-and-alignment]] | set by the ABI |

Make each assumption a compile-time check so a port fails loudly instead of silently:

```c
#include <assert.h>
#include <limits.h>
#include <stdint.h>

static_assert(CHAR_BIT == 8, "octet bytes required");
static_assert(sizeof(int) >= 4, "32-bit int required");
static_assert((-1 >> 1) == -1, "arithmetic right shift required");

int main(void)
{
    return 0;
}
```

GCC lists its choices in the "C Implementation" chapter of the GCC manual. `gcc -dM -E - </dev/null` prints the predefined macros (`__CHAR_UNSIGNED__`, `__SIZEOF_LONG__`, `__BYTE_ORDER__`) of the exact compiler and flags in use.

## Pitfalls

- `char c = getchar(); if (c == EOF)`: with unsigned `char` it is never true. Keep the result in an `int`.
- Storing binary data in `char` and comparing with `0xFF`. Use `uint8_t`.
- Linking objects built with different `-fshort-enums` settings: struct layouts disagree.
- `f(next(), next())` where the order matters. Call into named variables first.

## Related

- [[undefined-behavior]]
- [[c-standard-versions]]
- [[fixed-width-integers]]
- [[sequence-points]]
- [[snippet-static-assert]]
