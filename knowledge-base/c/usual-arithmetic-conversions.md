---
id: kb-usual-arithmetic-conversions
title: "Usual arithmetic conversions"
type: note
domain: c
tags: [c, integers, conversions]
difficulty: 3
status: draft
prerequisites: [kb-integer-promotion]
next: [kb-signed-vs-unsigned-arithmetic]
verified: false
updated: 2026-12-23
aliases: [balancing, type conversion rules]
sources: [tb-1-07-undefined-behavior-and-integer-rules]
---

# Usual arithmetic conversions

The usual arithmetic conversions are the rules that pick one common type for the two operands of a binary arithmetic, comparison or bitwise operator (and for the two result branches of `?:`). Shifts are the exception: the result has the type of the promoted left operand.

Apply in order:

1. If either operand is floating point, convert to the wider of `long double`, `double`, `float`.
2. Otherwise apply [[integer-promotion]] to both.
3. Same signedness: the lower-rank type converts to the higher rank.
4. Unsigned operand has rank greater than or equal to the signed one: **convert to the unsigned type**.
5. Else, if the signed type can represent every value of the unsigned type: convert to the signed type.
6. Else: convert both to the unsigned version of the signed type.

Rank order: `char` < `short` < `int` < `long` < `long long`.

| Expression | Common type on 32-bit Cortex-M | on 64-bit Linux/macOS |
|---|---|---|
| `int` with `unsigned` | `unsigned` | `unsigned` |
| `long` with `unsigned` | `unsigned long` (rule 6) | `long` (rule 5) |
| `int` with `uint16_t` | `int` | `int` |
| `int` with `size_t` | unsigned | unsigned |

```c
#include <assert.h>

int main(void)
{
    int minus_one = -1;
    unsigned one = 1u;

    /* -1 converts to UINT_MAX before comparing. */
    assert(!((unsigned)minus_one < one));

    long long wide = -1;
    assert(wide < one);          /* long long holds all unsigned values */
    return 0;
}
```

Writing `minus_one < one` directly gives the same false result; compile with `-Wextra` (which enables `-Wsign-compare` for C) to be told about it.

## Pitfalls

- `if (len - HEADER < 0)` with unsigned `len` is never true. Test `len < HEADER` before subtracting.
- `int i; i < strlen(s) - 1` on an empty string compares against `SIZE_MAX`.
- Expecting the assignment target to widen the computation: in `uint64_t p = a * b;` with 32-bit `a` and `b`, the multiply is done in 32 bits. Cast one operand first.
- `float f = adc / 4095;` with integer `adc` divides as integers. Write `4095.0f`; a plain `4095.0` pulls the whole expression into `double`, which the single-precision FPU of a Cortex-M4F does in software.

## Related

- [[integer-promotion]]
- [[signed-vs-unsigned-arithmetic]]
- [[fixed-width-integers]]
- [[ieee-754-floating-point]]
- [[sheet-gcc-flags]]
