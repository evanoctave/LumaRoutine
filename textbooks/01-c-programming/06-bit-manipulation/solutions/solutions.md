---
id: tb-1-06-bit-manipulation-solutions
title: "Bit manipulation: solutions"
type: doc
domain: c
tags: [solutions, bits]
updated: 2026-12-22
---

# 1.06 — Solutions: bit manipulation

Compiled versions of the code are in `ex_solutions.c`; `make test` in this directory runs their
assertions.

## 1. Number formats by hand

1. `0xB6` = `1011 0110` = 128+32+16+4+2 = **182**. As `int8_t` the top bit is set, so
   182 − 256 = **−74**.
2. 65536 − 300 = 65236 = **`0xFED4`**. Check by invert-and-add-one: 300 is `0x012C`, inverted
   `0xFED3`, plus 1.
3. `0xF38` = 3896. Bit 11 is set, so 3896 − 4096 = **−200**.
4. `1101 0111 1010 0010` = **`0xD7A2`**.

## 2. A register dump

`0xA80004A0`: the low half `0x04A0` = `0x0400 + 0x0080 + 0x0020`, so bits 10, 7 and 5 are set.

* bits 5:4 = `10`: **PA2 alternate function**
* bits 7:6 = `10`: **PA3 alternate function**
* bits 11:10 = `01`: **PA5 output**
* `0xA8` in the top byte: bits 31, 29, 27 set: **PA15, PA14, PA13 alternate function**

All others are inputs. Analog is `11`, the whole field, so setting both bits suffices and no clear is
needed:

```c
GPIOA->MODER |= GPIO_MODER_MODER5_Msk;
```

For any other target mode you must clear first.

## 3. Predict the output

```text
300 44
-16
1
0
1
8
```

* `a + b` is computed in `int`: 300. The cast reduces it modulo 256: 44.
* `m` promotes to `int` 15; `~15` is −16.
* `(uint8_t)~m` is `0xF0`; `~m` itself is −16, not 240. `-Wsign-compare` (part of `-Wextra`) may warn
  about the latter.
* `5u & 3u == 3u` parses as `5u & (3u == 3u)` = `5u & 1` = 1 (`-Wparentheses`). That it "looks
  right" is luck: `(5 & 3) == 3` is false.
* `1 << 2 + 1` is `1 << 3` = 8 (`-Wparentheses`).

## 4. Classification

| # | 32-bit `int` | 16-bit `int` |
|---|---|---|
| 1 `1 << 15` | defined, 32768 | **undefined**: 32768 does not fit in `int` |
| 2 `1U << 16` | defined, 65536 | **undefined**: count equals the width |
| 3 `(uint8_t)0xFF << 24` | **undefined**: promotes to `int`, result exceeds `INT_MAX` | **undefined**: count exceeds width |
| 4 `-8 >> 1` | implementation-defined (−4 with GCC) | implementation-defined |
| 5 `-1 << 4` | **undefined** | **undefined** |
| 6 `1UL << 31` | defined, 2147483648 | defined, same |
| 7 `0x8000 >> 15` | defined, 1 (`int`) | defined, 1: a hex constant that does not fit `int` takes type `unsigned int` |
| 8 `x * y` | **undefined**: both promote to `int`; 4294836225 > `INT_MAX` | defined: they become `unsigned int`; result is 1 (modulo 65536) |

Item 8 is the surprise: unsigned operands, signed overflow, and the *wider* target is the one that
is broken. Write `(uint32_t)x * y`.

## 5. Rotate part of a word

Isolate the field, rotate it within `w` bits, mask, and merge. Two boundaries matter: reduce `n`
modulo `w` (not 32), and skip the shifts when the reduced count is 0, because `w - 0` may be 32.
See `rotl_width`. For the example: `0x234 << 4` = `0x2340`, `0x234 >> 8` = `0x2`, OR and mask with
`0xFFF` gives `0x342`, hence `0xABCD1342`.

## 6. The field writer

| Defect | Exposure |
|---|---|
| `~mask << pos` is `(~mask) << pos`: the zeros shifted in **clear every bit below the field** | `*reg = 0xFFFFFFFF`, pos 8, width 4: bits 0–7 are lost |
| `1 << width` is a signed shift: undefined for width 31 and 32 | width 32 under UBSan |
| `val` promotes to signed `int`; `val << pos` can overflow | val 0xFF, pos 24 |
| `val` is not masked or checked: it spills into the neighbour | width 4, val 0x1F sets the bit above the field |
| `uint8_t val` limits fields to 8 bits and silently truncates a wider argument at the call | width 12, val 0x123 |
| `pos >= 32` or `pos + width > 32` is not rejected | pos 32 |
| two volatile read-modify-writes: hardware sees the field as 0 in between, and on a register with w1c bits each one acknowledges flags | only hardware (or a mock that logs writes) |

The corrected `set_field` in `ex_solutions.c` validates, uses unsigned arithmetic, reads once and
writes once. It is still not atomic against an interrupt that writes the same register; that needs a
critical section or a set/reset register.

## 7. The lost top half

`align` is `uint32_t`; `1` is `int` and is converted to `unsigned int`, so `align - 1` is the 32-bit
value `0x0000000F` and `~` gives `0xFFFFFFF0`. Only then, for the `&` with a `uint64_t`, is it
converted to 64 bits, by **zero** extension: `0x00000000FFFFFFF0`. The result is `0x23456780`:
the `1` at bit 32 is gone. Fix by widening before complementing:

```c
return addr & ~((uint64_t)align - 1u);
```

A test with any address above `0xFFFFFFFF` catches it. `-Wconversion` does not: every conversion
here preserves the value of its operand, which is why the test matters.

## 8. Free-running indices

1. Both operands promote to `int`: 3 − 250 = −247. Converting to `uint8_t` reduces modulo 256:
   −247 + 256 = **9**.
2. Without the cast the `int` −247 is used. Compared with the capacity it looks "less than 16", and
   converted to `size_t` it is enormous.
3. The counter wraps 255 → 0, but 255 % 10 = 5 and 0 % 10 = 0: slots 6 to 9 are skipped, so writes
   land on unread data. The mapping from counter to slot is continuous across the wrap only if the
   capacity divides 256.
4. **128.** The difference must represent every count from 0 to the capacity inclusive, so the
   capacity is at most 255, and it must be a power of two. With 256, full and empty both give 0.

## 9. Contiguous blocks

Keep the length of the current run of clear bits; a set bit resets it. When the run reaches `n`, the
start is `i + 1 - n`. At a word boundary, a word equal to `UINT32_MAX` resets the run and is skipped
whole. `n == 0` is rejected (there is no meaningful start); `n > nbits` falls out naturally as "not
found". The search is linear in `nbits` in the worst case. See `find_run`.

## 10. Q8.8

1. 2.5 × 256 = **640**; −1.25 × 256 = **−320**. Product 640 × (−320) = −204800 in Q16.16. Add 128:
   −204672; floor of −204672 / 256 = −799.5 is **−800**, which is −800 / 256 = −3.125 exactly.
2. Widen, add half (128), floor-divide by 256 using `~(~v >> 8)` for negative `v`, saturate.
3. `milli * 256` in 64 bits, add ±500 according to the sign, divide by 1000. C division truncates
   toward zero, so adding a half with the sign of the value rounds to nearest with ties away from
   zero. −2 milli is −0.512 steps and rounds to −1.

## 11. What the check cannot see

1. `01 01` and `02 02` both XOR to 0; their sums are 2 and 4. `01 03` and `02 02` both sum to 4;
   their XORs are 2 and 0.
2. Byte `0x01`: seven shifts move the 1 to the top (`0x80`); on the eighth it falls out, leaving 0,
   XOR `0x07` = **`0x07`**. Byte `0x80`: it falls out on the first shift (`0x07`), then `0E`, `1C`,
   `38`, `70`, `E0`; on the seventh shift the top bit of `E0` is set: `C0 ^ 07 = C7`; on the eighth:
   `8E ^ 07` = **`0x89`**.
3. A single-bit error adds $E(x) = x^k$ to the message with its CRC. It goes undetected only if
   $G(x)$ divides $x^k$. The only divisors of $x^k$ are powers of $x$, and a $G$ with two or more
   terms is not a power of $x$.

## 12. A six-byte record

Count the bits: event needs 8 (201 codes), severity 2, channel 4, temperature 1651 steps → 11,
battery 2501 steps of 2 mV → 12 (1 mV would need 13 and leave no reserved bit), sequence 8. That is
45; version 2 makes 47; 1 reserved makes 48.

| Bits (47 is the MSB of byte 0) | Field | Encoding |
|---|---|---|
| 47:46 | version | 1 |
| 45:38 | event | binary |
| 37:36 | severity | binary |
| 35:32 | channel | binary |
| 31:21 | temperature | deci-degrees + 400 (offset binary) |
| 20:9 | battery | millivolts / 2, rounded |
| 8:1 | sequence | binary |
| 0 | reserved | writer sends 0, reader ignores |

Bytes are sent most significant first. Offset binary avoids sign extension on decode. A reader
rejects unknown versions and reports out-of-range codes (channel 12–15, temperature above 1650) as
corruption; the record has no checksum, so the log format around it should carry a CRC per block.
A one-bit field can use the reserved bit if "0" keeps the old meaning; anything larger needs a new
version. See `sample_encode` and `sample_decode`. Other layouts are equally valid if every item in
the exercise is documented.
