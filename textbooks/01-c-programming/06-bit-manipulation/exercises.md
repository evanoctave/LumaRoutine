---
id: tb-1-06-bit-manipulation-exercises
title: "Bit manipulation: exercises"
type: doc
domain: c
tags: [exercises, bits]
updated: 2026-12-22
---

# 1.06 — Exercises: bit manipulation

Work on paper first where the exercise says so, then check with a program. Assume a 32-bit `int`
unless stated otherwise. For implementation exercises, write a test program with `assert` and build
it with `-std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined`.

## 1. Number formats by hand (★, concept)

Without a calculator or a program:

1. What is the value of the byte `0xB6` as a `uint8_t`, and as an `int8_t`?
2. Write $-300$ as a 16-bit two's complement number in hex.
3. A 12-bit two's complement sensor reading is `0xF38`. What signed value is it?
4. Write `1101 0111 1010 0010` in hex.

## 2. A register dump (★, analysis)

`GPIOA->MODER` on an STM32F446 reads `0xA80004A0`. Each pin owns two bits (pin $n$ at bits
$2n+1:2n$): 00 input, 01 output, 10 alternate function, 11 analog. List the mode of every pin that is
not an input. Then write the single C statement that changes only PA5 to analog mode.

## 3. Predict the output (★★, predict-the-output)

Give the output of each line, then compile and compare. The compiler will warn about some lines;
explain each warning.

```c
uint8_t a = 200, b = 100, m = 0x0F;
printf("%d %u\n", a + b, (unsigned)(uint8_t)(a + b));
printf("%d\n", ~m);
printf("%d\n", (uint8_t)~m == 0xF0);
printf("%d\n", ~m == 0xF0);
printf("%u\n", 5u & 3u == 3u);
printf("%d\n", 1 << 2 + 1);
```

## 4. Defined, implementation-defined or undefined? (★★, analysis)

Classify each expression twice: for a target with 32-bit `int` (Cortex-M) and for one with 16-bit
`int` and 32-bit `long` (AVR). Give the value where there is one.

1. `1 << 15`
2. `1U << 16`
3. `(uint8_t)0xFF << 24`
4. `-8 >> 1`
5. `-1 << 4`
6. `1UL << 31`
7. `0x8000 >> 15`
8. `x * y`, where `uint16_t x = 0xFFFF, y = 0xFFFF;`

## 5. Rotate part of a word (★★, implementation)

Write `uint32_t rotl_width(uint32_t x, unsigned w, unsigned n)` that rotates only the low `w` bits
($1 \le w \le 32$) of `x` left by `n` places (any `n`) and leaves the other bits unchanged.
Example: `rotl_width(0xABCD1234, 12, 4)` is `0xABCD1342`. No shift may be undefined for any input.

## 6. The field writer that mostly works (★★★, debugging)

```c
/* Set the `width`-bit field at bit `pos` of *reg to `val`. */
void set_field(volatile uint32_t *reg, uint8_t pos, uint8_t width, uint8_t val)
{
    uint32_t mask = (1 << width) - 1;
    *reg &= ~mask << pos;
    *reg |= val << pos;
}
```

It passed a test that wrote a 4-bit field at position 0 of a zeroed variable. Find every defect.
For each, give arguments and a starting register value that expose it, or explain why only hardware
would. Then write a corrected version.

## 7. The address that lost its top half (★★★, debugging)

A host tool that prepares flash images uses:

```c
uint64_t align_down(uint64_t addr, uint32_t align)   /* align: power of two */
{
    return addr & ~(align - 1);
}
```

It has worked for a year on addresses like `0x08004123`. Say what it returns for
`align_down(0x123456789, 16)`, explain each conversion that leads there, fix it, and name a test that
would have caught it.

## 8. Free-running ring indices (★★★, analysis)

A ring buffer holds 16 bytes. `uint8_t head, tail` increase forever and are masked with `& 15u` when
indexing.

1. `head` is 3 and `tail` is 250. How many bytes are stored? Show the arithmetic as C performs it,
   including promotions.
2. Why does `head - tail` without a cast give the wrong answer here?
3. What goes wrong if the capacity is changed to 10 and `&` to `%`?
4. What is the largest capacity this scheme supports with `uint8_t` counters, and why?

## 9. Contiguous blocks (★★★, implementation)

Given a bitmap as `const uint32_t *words` with `nbits` valid bits (1 means used), write

```c
bool find_run(const uint32_t *words, size_t nbits, size_t n, size_t *start);
```

which finds the lowest index at which `n` consecutive bits are all clear. Runs may cross word
boundaries. Define and test the behaviour for `n == 0` and for `n > nbits`. Skip fully used words
without looking at their bits one by one.

## 10. Q8.8 arithmetic (★★★, implementation)

`int16_t` holds Q8.8 values.

1. By hand, find the raw values of 2.5 and $-1.25$, and compute their Q8.8 product.
2. Write `q8_8_mul`, rounding to nearest (ties toward $+\infty$) and saturating. Do not right-shift a
   negative number.
3. Write `int16_t q8_8_from_milli(int32_t milli)`, converting thousandths to Q8.8, rounding to
   nearest with ties away from zero, and saturating.

## 11. What the check cannot see (★★★, analysis)

1. Give two different 2-byte messages with the same XOR checksum but different additive checksums,
   and two with the same additive checksum but different XOR checksums.
2. Compute by hand the CRC-8 (polynomial `0x07`, initial value 0, MSB first, no final XOR) of the
   single byte `0x01` and of the single byte `0x80`.
3. Explain, using polynomial division, why a CRC whose generator has at least two terms detects every
   single-bit error.

## 12. A six-byte record (★★★★, design)

A data logger stores millions of samples, so size matters. Each sample has:

| Field | Range and resolution |
|---|---|
| event code | 0 to 200 |
| severity | 4 levels |
| channel | 0 to 11 |
| temperature | $-40.0$ to $125.0$ °C in 0.1 steps |
| battery | 0 to 5000 mV (2 mV resolution is acceptable) |
| sequence number | 0 to 255 |

Design a record of exactly 6 bytes that also carries a format version and keeps at least one bit
reserved. Document every bit position, the byte order, how the signed quantity is represented, what
a reader does with an unknown version or an out-of-range code, and how you could add a field later.
Implement encode and decode and test the extremes.
