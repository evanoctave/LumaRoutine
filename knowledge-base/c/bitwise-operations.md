---
id: kb-bitwise-operations
title: "Bitwise operations"
type: note
domain: c
tags: [c, bits, registers]
difficulty: 1
status: draft
prerequisites: [kb-fixed-width-integers]
next: [kb-bit-fields]
verified: false
updated: 2026-12-23
aliases: [bit manipulation, masks, shifts]
sources: [tb-1-06-bit-manipulation]
---

# Bitwise operations

Bitwise operators act on each bit of an integer: `&` (AND), `|` (OR), `^` (exclusive OR), `~` (NOT), `<<` and `>>` (shift). Firmware uses them to change some bits of a register without disturbing the others. Apply them to unsigned types.

| Task | Expression |
|---|---|
| set bit n | `x \|= 1u << n;` |
| clear bit n | `x &= ~(1u << n);` |
| toggle bit n | `x ^= 1u << n;` |
| test bit n | `(x & (1u << n)) != 0` |
| mask of w low bits (w from 1 to 31) | `(1u << w) - 1u` |
| extract field | `(x >> pos) & mask` |
| insert field | `x = (x & ~(mask << pos)) \| ((v & mask) << pos);` |
| lowest set bit | `x & (0u - x)` |
| power of two | `x != 0 && (x & (x - 1u)) == 0` |

```c
#include <assert.h>
#include <stdint.h>

static uint32_t set_field(uint32_t reg, unsigned pos, uint32_t mask, uint32_t v)
{
    return (reg & ~(mask << pos)) | ((v & mask) << pos);
}

int main(void)
{
    uint32_t r = 0xFFFFFFFFu;
    r = set_field(r, 4, 0xFu, 0x5u);
    assert(r == 0xFFFFFF5Fu);
    assert(((r >> 4) & 0xFu) == 0x5u);
    assert((0x58u & (0u - 0x58u)) == 0x08u);
    return 0;
}
```

For a shift, `x << n` multiplies an unsigned value by $2^n$ (modulo $2^N$) and `x >> n` divides by $2^n$, discarding the remainder.

## Pitfalls

- `if (x & mask == 0)` parses as `x & (mask == 0)`: `==` binds tighter than `&`. Parenthesise.
- Shifting by the type's width or more is [[undefined-behavior]]; `1u << 32` is not zero. For 64-bit masks use `UINT64_C(1) << n`, not `1 << n`.
- `1 << 31` overflows a signed `int`. Write `1u << 31`.
- Using `&&` or `!` where `&` or `~` was meant.
- `REG |= bit;` is three steps (read, modify, write); an interrupt between them loses an update ([[critical-sections]]). STM32 general-purpose I/O has the `BSRR` register for atomic set and reset.

## Related

- [[bit-fields]]
- [[integer-promotion]]
- [[bit-manipulation-tricks]]
- [[memory-mapped-io]]
- [[snippet-bit-set-clear-toggle]]
- [[snippet-bit-field-extract-insert]]
- [[sheet-c-operator-precedence]]
