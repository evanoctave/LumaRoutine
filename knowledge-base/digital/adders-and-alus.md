---
id: kb-adders-and-alus
title: "Adders and ALUs"
type: note
domain: digital
tags: [digital, arithmetic, flags]
difficulty: 2
status: draft
prerequisites: [kb-combinational-logic]
next: []
verified: false
updated: 2026-12-23
aliases: [ALU, carry, overflow flag, full adder, NZCV]
sources: [tb-5-07-digital-logic, tb-3-01-computer-organization-and-data-representation]
---

# Adders and ALUs

An adder is the combinational circuit that adds binary numbers; an arithmetic logic unit (ALU) is the processor block that selects among add, subtract, logic and shift operations and reports status flags.

## Full adder

$$s = a \oplus b \oplus c_{in} \qquad c_{out} = ab + c_{in}(a \oplus b)$$

Chaining $N$ of them gives a ripple-carry adder whose delay grows linearly with $N$. Carry-lookahead and prefix adders compute carries from generate ($g = ab$) and propagate ($p = a \oplus b$) signals to get roughly logarithmic delay. FPGAs have dedicated carry chains, so write `+`.

Subtraction reuses the adder: $a - b = a + \overline{b} + 1$, see [[twos-complement]].

## Flags (the NZCV set of Arm)

| Flag | Set when |
|---|---|
| N | Result's top bit is 1 |
| Z | Result is zero |
| C | Unsigned carry out of an add. After a subtract, C = 1 means **no** borrow |
| V | Signed overflow: operands of equal sign give a result of the other sign (add) |

```c
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint32_t r; bool n, z, c, v; } alu_out;

static inline alu_out add_with_carry(uint32_t a, uint32_t b, bool cin) {
    uint64_t wide = (uint64_t)a + b + cin;
    uint32_t r = (uint32_t)wide;
    return (alu_out){ r, (r >> 31) != 0, r == 0, (wide >> 32) != 0,
                      ((~(a ^ b) & (a ^ r)) >> 31) != 0 };
}
/* a - b  ==  add_with_carry(a, ~b, true) */
```

## Pitfalls

- Treating C as signed overflow, or V as unsigned overflow. They answer different questions.
- Assuming x86 borrow polarity on Arm after a subtract.
- Detecting signed overflow in C after the fact: the overflow is already undefined behavior, see [[integer-overflow-in-c]].
- In Verilog, losing the carry because the result is only $N$ bits wide; assign to `{cout, sum}`.
- Mixing signed and unsigned operands in Verilog makes the whole expression unsigned.

## Related

[[twos-complement]] · [[combinational-logic]] · [[cortex-m-registers]] · [[thumb-instruction-set]] · [[snippet-saturating-add]]
