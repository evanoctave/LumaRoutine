---
id: kb-signed-vs-unsigned-arithmetic
title: "Signed versus unsigned arithmetic"
type: note
domain: c
tags: [c, integers]
difficulty: 2
status: draft
prerequisites: [kb-fixed-width-integers]
next: [kb-integer-overflow-in-c]
verified: false
updated: 2026-12-23
aliases: [signedness]
sources: [tb-1-07-undefined-behavior-and-integer-rules, tb-3-01-computer-organization-and-data-representation]
---

# Signed versus unsigned arithmetic

Signed and unsigned integers can hold identical bit patterns but follow different rules. Unsigned arithmetic is defined to be modular (the result is reduced modulo $2^N$). Signed arithmetic that leaves the type's range is [[undefined-behavior]].

For width $N$:

$$\text{unsigned: } [0,\ 2^N-1] \qquad \text{signed (two's complement): } [-2^{N-1},\ 2^{N-1}-1]$$

| Operation | Unsigned | Signed |
|---|---|---|
| overflow of `+ - *` | wraps | undefined |
| `>>` | fills with 0 | negative value: implementation-defined |
| `<<` into or past the top bit | bits discarded | undefined |
| conversion of an out-of-range value *to* this type | wraps (defined) | implementation-defined |
| `/` and `%` | rounds down | truncates toward zero; `-7 / 2 == -3`, `-7 % 2 == -1` |

Modular subtraction is what makes elapsed-time measurement survive counter wrap-around, provided the real interval is shorter than one full period:

```c
#include <assert.h>
#include <stdint.h>

static uint32_t elapsed(uint32_t now, uint32_t start)
{
    return now - start;
}

int main(void)
{
    assert(elapsed(5u, 0xFFFFFFF0u) == 21u);
    assert(-7 / 2 == -3 && -7 % 2 == -1);
    return 0;
}
```

Rule of thumb: unsigned for bit masks, registers, wrap-around counters and byte buffers; signed for quantities that are subtracted or can be negative. Do not mix them in one expression without an explicit, range-checked conversion.

## Pitfalls

- `for (unsigned i = n - 1; i >= 0; i--)` never terminates. Use `for (size_t i = n; i-- > 0; )`.
- `if (now > start + timeout)` breaks at wrap-around. Use `now - start >= timeout`.
- `x % 2 == 1` is false for negative odd `x`. Use `x % 2 != 0`.
- Declaring a value unsigned "so it cannot be negative": a negative result silently becomes a huge positive one, which passes a lower-bound check.

## Related

- [[usual-arithmetic-conversions]]
- [[integer-overflow-in-c]]
- [[twos-complement]]
- [[snippet-millis-timeout-wraparound]]
- [[snippet-circular-index]]
