---
id: kb-integer-promotion
title: "Integer promotion"
type: note
domain: c
tags: [c, integers, conversions]
difficulty: 2
status: draft
prerequisites: [kb-fixed-width-integers]
next: [kb-usual-arithmetic-conversions]
verified: false
updated: 2026-12-23
aliases: [integral promotion]
sources: [tb-1-07-undefined-behavior-and-integer-rules]
---

# Integer promotion

Integer promotion is the rule that any operand narrower than `int` (`char`, `short`, `_Bool`, `uint8_t`, `uint16_t`, narrow bit-fields) is converted before arithmetic: to `int` if `int` can hold every value of the original type, otherwise to `unsigned int`. There is therefore no 8-bit or 16-bit arithmetic in C on a 32-bit machine, and an unsigned narrow type usually becomes a **signed** `int`.

It applies to the operands of unary `+ - ~`, both shift operands, most binary operators (as the first step of the [[usual-arithmetic-conversions]]), and variadic arguments such as those of `printf`.

```c
#include <assert.h>
#include <stdint.h>

int main(void)
{
    uint8_t a = 200, b = 100, mask = 0x0F;

    assert(a + b == 300);                /* computed as int, no wrap */
    assert((uint8_t)(a + b) == 44);      /* wraps only on conversion back */
    assert(~mask == -16);                /* int 0xFFFFFFF0, not 0xF0 */
    assert((uint8_t)~mask == 0xF0);

    uint16_t x = 65535;
    uint32_t sq = (uint32_t)x * x;       /* without the cast: signed overflow */
    assert(sq == UINT32_C(4294836225));
    return 0;
}
```

The last case assumes a 32-bit `int`: `x * x` would promote both operands to `int`, and 4294836225 is larger than `INT_MAX` (2147483647), which is [[integer-overflow-in-c|signed overflow]] and therefore undefined, although every variable in sight is unsigned.

## Pitfalls

- `if (~reg8 == 0xF0)` is always false. Cast the result back to `uint8_t` first.
- `byte << 24` where `byte` is a `uint8_t` with value 128 or more shifts a 1 into the sign bit of an `int`: undefined. Write `(uint32_t)byte << 24`.
- Multiplying two `uint16_t` values without casting one to `uint32_t`.
- Testing on a PC and assuming a 16-bit-`int` target (such as AVR on the Arduino Uno) behaves the same. There `uint16_t` promotes to `unsigned int`, and `uint8_t` still promotes to `int`.

## Related

- [[usual-arithmetic-conversions]]
- [[fixed-width-integers]]
- [[signed-vs-unsigned-arithmetic]]
- [[bitwise-operations]]
- [[undefined-behavior]]
