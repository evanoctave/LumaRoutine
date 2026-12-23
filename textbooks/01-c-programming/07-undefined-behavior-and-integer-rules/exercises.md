---
id: tb-1-07-undefined-behavior-and-integer-rules-exercises
title: "Exercises: Undefined behavior and the integer rules"
type: doc
domain: c
tags: [c, undefined-behavior, exercises]
updated: 2026-12-22
---

# Exercises: undefined behavior and the integer rules

Answer on paper before you compile. Unless an exercise says otherwise, `int` is 32 bits, `char` is 8 bits and the target uses two's complement. Stars show difficulty. Worked solutions are kept separately.

## 1. Which kind of behaviour? ★ (concept)

Classify each as **defined**, **implementation-defined**, **unspecified** or **undefined**, and justify each in one sentence.

1. `UINT32_MAX + 1u`
2. `INT32_MAX + 1`
3. The order in which `a()` and `b()` are called in `x = a() - b();`
4. `(int8_t)130`
5. `-16 >> 2`
6. Reading `p[10]` where `p` points to an array of 10 elements
7. `sizeof(long)`

## 2. Promotions ★ (predict the output)

```c
uint8_t a = 250, b = 10;
uint16_t c = 65535;
uint8_t s = a + b;
printf("%d %d %d\n", a + b, s, (a + b) > 255);
printf("%d %d\n", c + 1, (uint16_t)(c + 1));
printf("%d %d %d\n", ~b, b - a, (uint8_t)(b - a));
printf("%d %zu %zu\n", a << 4, sizeof(a + b), sizeof s);
```

## 3. Two machines, one source ★★ (predict the output)

Give the value (0 or 1) of each expression on 64-bit Linux (LP64) and on a Cortex-M (ILP32). Name the conversion applied in each case.

```c
-1 < 1u
-1L < 1u
sizeof(int) > -1
(uint16_t)1 - 2 < 0
(uint32_t)1 - 2 < 0
```

## 4. Find the undefined inputs ★★ (analysis)

For each function, give the exact set of argument values for which a call is undefined.

```c
int      f(int a, int b)           { return a / b; }
int      g(int x)                  { return x << 4; }
int      h(int x)                  { return -x; }
unsigned k(unsigned x, unsigned n) { return x >> n; }
int      m(uint16_t a)             { return a * a; }
```

## 5. Two loops ★★ (debugging)

Each was written with a short, non-empty buffer in mind. For each, describe every input for which it misbehaves, what happens, and write a corrected loop.

```c
size_t sum_reverse(const uint8_t *p, size_t n)
{
    size_t s = 0;
    for (size_t i = n - 1; i >= 0; i--)
        s += p[i];
    return s;
}

void clear(uint8_t *dst, int n)
{
    for (uint8_t i = 0; i < n; i++)
        dst[i] = 0;
}
```

## 6. Checked subtraction and multiplication ★★★ (implementation)

Implement, in standard C11, using no type wider than 32 bits and no compiler builtins:

```c
bool checked_sub_i32(int32_t a, int32_t b, int32_t *out);
bool checked_mul_i32(int32_t a, int32_t b, int32_t *out);
```

Each returns `false` and leaves `*out` unchanged when the mathematical result does not fit. Neither may execute undefined behaviour for any input. Test every pair drawn from a list of boundary values (a test may use `int64_t` as the reference) under UBSan.

## 7. The check that became something else ★★★ (analysis)

The author intends this to detect a position that would wrap when advanced:

```c
int still_forward(int pos, int len) { return pos + len >= pos; }
```

GCC 13 and Clang 18 at `-O2` both produce, for x86-64 (`pos` arrives in `edi`, `len` in `esi`):

```text
still_forward:
        mov     eax, esi
        not     eax
        shr     eax, 31
        ret
```

1. What does the generated code compute?
2. Which assumption permits the transformation?
3. For which inputs does the result differ from what the author expected?
4. Rewrite the function so that it answers the author's question with defined behaviour.

## 8. Sequence numbers ★★★ (implementation)

A protocol numbers its frames with a `uint32_t` that wraps. Write `bool seq_before(uint32_t a, uint32_t b)`, true when `a` was issued before `b`. State the precondition under which the question has an answer at all, and test across the wrap. Do not convert to a signed type.

## 9. A pointer bounds check ★★★ (debugging)

`p` and `end` delimit a receive buffer, and `len` was read from it.

```c
int check(const uint8_t *p, const uint8_t *end, uint32_t len)
{
    if (p + 4 + len > end)
        return -1;
    return 0;
}
```

Give two distinct reasons this can accept or mishandle a hostile `len`, including what differs on a 32-bit target. Write a correct version and state its precondition.

## 10. Validate a calibration blob ★★★ (design)

A sensor's calibration data is loaded from external flash into a buffer of `L` bytes. It starts with a header: `magic` (u32), `count` (u16), `stride` (u16), `data_offset` (u32), all little-endian. It is followed, at `data_offset` from the start of the blob, by `count` entries of `stride` bytes; the firmware reads the first 8 bytes of each entry and must accept future, longer entries.

Write (as numbered steps or pseudocode) the complete validation in the order it must happen, say for each arithmetic step why it cannot overflow or wrap on a 32-bit target, and list the test inputs you would use.

## 11. A float on the wire ★★★★ (implementation)

Implement `void store_float_le(unsigned char out[4], float v)` and `float load_float_le(const unsigned char in[4])`. They must not depend on the host's byte order or alignment rules and must not violate the effective type rule. State what you assume about `float` and make the build fail if the checkable part of that assumption is false.

## 12. Port it to an Arduino Uno ★★★★ (analysis)

On the Uno, `int` is 16 bits and `long` 32 bits. For each line, give the behaviour there and on a 32-bit-`int` target, and repair the lines that need it.

```c
uint32_t a = 200 * 200;
uint16_t x = 60000u, y = 10000u;
bool over = (x + y) > 65000u;
uint8_t v = 255;
uint16_t w = v << 8;
uint32_t bit20 = 1 << 20;
uint32_t minute_ms = 60 * 1000;
```
