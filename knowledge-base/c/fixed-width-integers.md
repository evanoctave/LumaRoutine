---
id: kb-fixed-width-integers
title: "Fixed-width integer types"
type: note
domain: c
tags: [c, integers, types]
difficulty: 1
status: draft
prerequisites: []
next: [kb-integer-promotion]
verified: false
updated: 2026-12-23
aliases: [stdint, uint32_t]
sources: [tb-1-07-undefined-behavior-and-integer-rules]
---

# Fixed-width integer types

Fixed-width integers are the typedefs in `<stdint.h>` whose size is stated in the name. The built-in types `int` and `long` only have minimum ranges, so their sizes change between platforms. Use fixed-width types wherever the size is part of the contract: registers, wire formats, file formats.

| Family | Meaning | Use for |
|---|---|---|
| `uint8_t`, `int32_t`, ... | exactly N bits, no padding, two's complement | layouts, registers, protocols |
| `uint_least16_t` | smallest type with at least N bits | portability to unusual machines |
| `uint_fast16_t` | a "fast" type with at least N bits | counters where size is free |
| `uintptr_t` | unsigned integer that can hold a `void *` | address arithmetic |
| `size_t` (`<stddef.h>`) | result of `sizeof` | object sizes and array indices |

| Typical size in bytes | `int` | `long` | `long long` | pointer |
|---|---|---|---|---|
| 32-bit Arm Cortex-M | 4 | 4 | 8 | 4 |
| 64-bit Linux and macOS (LP64) | 4 | 8 | 8 | 8 |
| 64-bit Windows (LLP64) | 4 | 4 | 8 | 8 |

Print them with the macros from `<inttypes.h>`, and build constants with `UINT32_C` and friends:

```c
#include <inttypes.h>
#include <stdio.h>

int main(void)
{
    uint32_t ticks = UINT32_C(4000000000);
    int64_t delta = -5;
    printf("ticks=%" PRIu32 " delta=%" PRId64 "\n", ticks, delta);
    return 0;
}
```

## Pitfalls

- Printing a `uint32_t` with `%u`. On `arm-none-eabi` toolchains `uint32_t` is usually `unsigned long`, so code that is silent on a PC warns (and is formally wrong) on the target.
- Assuming `uint8_t` arithmetic happens in 8 bits. Operands are first promoted to `int`; see [[integer-promotion]].
- Using `uint8_t` as a loop counter for a limit above 255: the loop never ends.
- Using plain `char` for bytes. Whether `char` is signed is [[implementation-defined-behavior]].
- Assuming the exact-width types always exist. They are optional in the standard, though present on all mainstream targets.

## Related

- [[integer-promotion]]
- [[signed-vs-unsigned-arithmetic]]
- [[sheet-c-integer-types-and-limits]]
- [[sheet-printf-format-specifiers]]
- [[twos-complement]]
