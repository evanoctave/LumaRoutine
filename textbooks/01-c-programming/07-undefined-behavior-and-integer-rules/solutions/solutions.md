---
id: tb-1-07-undefined-behavior-and-integer-rules-solutions
title: "Solutions: Undefined behavior and the integer rules"
type: doc
domain: c
tags: [c, undefined-behavior, solutions]
updated: 2026-12-22
---

# Solutions

Code for exercises 6, 8, 9 and 11 is in `exercise_solutions.c`; `make test` and `make SAN=1 test` build and run it.

## 1. Which kind of behaviour?

1. **Defined.** Unsigned arithmetic is modulo 2^32; the result is 0.
2. **Undefined.** Signed overflow.
3. **Unspecified.** Either order is allowed and it need not be documented.
4. **Implementation-defined.** 130 does not fit in `int8_t` (which is converted to, not computed in). GCC and Clang give 130 - 256 = -126.
5. **Implementation-defined.** Right shift of a negative value. GCC and Clang shift arithmetically, giving -4.
6. **Undefined.** The array ends at index 9. `p + 10` may be formed and compared, not dereferenced.
7. **Implementation-defined.** 8 on LP64, 4 on ILP32.

## 2. Promotions

```text
260 4 1
65536 0
-11 -240 16
4000 4 1
```

`a` and `b` promote to `int`, so `a + b` is 260; only the assignment to `s` reduces it modulo 256. `c + 1` is the `int` 65536 (this output assumes 32-bit `int`), and the cast reduces it to 0. `~b` flips all 32 bits of the `int` 10, giving -11. `b - a` is -240, which modulo 256 is 16. `sizeof(a + b)` is the size of `int`; `sizeof s` is 1.

## 3. Two machines, one source

| Expression | LP64 | ILP32 | Reason |
|---|---|---|---|
| `-1 < 1u` | 0 | 0 | equal rank, so -1 converts to `unsigned int` |
| `-1L < 1u` | 1 | 0 | LP64: `long` holds every `unsigned`, so compare as `long`. ILP32: it cannot, so both become `unsigned long` |
| `sizeof(int) > -1` | 0 | 0 | -1 converts to `size_t`, the largest value |
| `(uint16_t)1 - 2 < 0` | 1 | 1 | promoted to `int`; the result is -1 |
| `(uint32_t)1 - 2 < 0` | 0 | 0 | stays unsigned; no unsigned value is below 0 |

## 4. Undefined inputs

- `f`: `b == 0` (any `a`), and `a == INT_MIN && b == -1`, because the quotient 2^31 does not fit.
- `g`: `x < 0`, and `x > INT_MAX / 16` (that is, `x >= 134217728`), because x times 16 is not representable. GCC documents leniency here; the standard does not offer it.
- `h`: only `x == INT_MIN`.
- `k`: `n >= 32`. Every `x` is fine.
- `m`: `a >= 46341`, since 46340² = 2,147,395,600 fits and 46341² = 2,147,488,281 does not. The unsigned parameter type is no protection: `a` promotes to `int`.

## 5. Two loops

`sum_reverse`: `i >= 0` is always true for `size_t`. After `i == 0`, `i--` gives `SIZE_MAX` and `p[SIZE_MAX]` is out of bounds. It therefore fails for **every** `n`, including the short buffers it was written for, after having visited all the valid elements. With `n == 0` the first access is already out of bounds.

```c
for (size_t i = n; i-- > 0; )
    s += p[i];
```

The condition tests the value before the decrement, so the body sees n-1 down to 0 and nothing at all when `n == 0`.

`clear`: `i` can never exceed 255. For `n > 255`, `i < n` is always true, `i` wraps from 255 to 0 and the loop never ends, rewriting the first 256 bytes. For `n <= 0` it correctly does nothing.

```c
for (int i = 0; i < n; i++)
    dst[i] = 0;
```

or take `size_t n` and use a `size_t` index (or call `memset`). The index type must cover the whole range of the bound.

## 6. Checked subtraction and multiplication

**Subtraction.** `a - b` overflows upward only when `b < 0` and `a > INT32_MAX + b`, downward only when `b > 0` and `a < INT32_MIN + b`. Each guard moves toward zero from the limit, so evaluating it cannot overflow. You cannot implement this as `add(a, -b)`, because `-INT32_MIN` is itself undefined.

**Multiplication.** Split by the signs of the operands and compare with a quotient:

| Signs | Product exceeds the range when |
|---|---|
| a > 0, b > 0 | `a > INT32_MAX / b` |
| a > 0, b <= 0 | `b < INT32_MIN / a` |
| a <= 0, b > 0 | `a < INT32_MIN / b` |
| a < 0, b <= 0 | `b < INT32_MAX / a` |

`a == 0` must be excluded from the last row to avoid dividing by zero. None of the divisions is `INT32_MIN / -1`: where `INT32_MIN` is the dividend the divisor is positive. Integer division truncates toward zero, which gives the correct boundary in all four cases. Include -46341, -46340, 46340, 46341 and ±65536 in the tests, as well as both limits.

## 7. The check that became something else

1. `not` then `shr 31` yields 1 when the sign bit of `len` is clear: the function returns `len >= 0`.
2. Signed overflow does not happen, so `pos + len >= pos` can be simplified algebraically to `len >= 0`.
3. The author expected 0 when the sum wraps. With `pos = INT_MAX, len = 1` the compiled function returns 1. For all inputs where the sum is representable it agrees with the mathematics.
4. "Can I advance `pos` by `len` without leaving the range of `int`, moving forward?"

```c
bool still_forward(int pos, int len)
{
    return len >= 0 && (pos <= 0 || len <= INT_MAX - pos);
}
```

For `pos <= 0` and `len >= 0` the sum lies between `pos` and `len`, so it is representable; for `pos > 0` the subtraction is safe. If the real requirement is "stays inside a buffer", check against the buffer size instead.

## 8. Sequence numbers

"Before" is meaningless on a circle without a limit on how far apart the two numbers can be. Precondition: the true distance between the two is less than 2^31.

```c
uint32_t distance = b - a;                    /* modulo 2^32 */
return distance != 0 && distance < UINT32_C(0x80000000);
```

`b - a` is the number of steps forward from `a` to `b`. Under the precondition, a forward distance below half the circle means `a` came first. The common alternative `(int32_t)(a - b) < 0` relies on an implementation-defined conversion; it works on GCC and Clang, but the version above needs no such assumption. A distance of exactly 2^31 is ambiguous; this function reports `false` both ways, which is why the precondition excludes it. TCP and the Linux `time_before` macros use the same idea.

## 9. A pointer bounds check

First, `p + 4 + len` may point far outside the buffer. Forming such a pointer is undefined, so the compiler may assume it did not happen, and may, for instance, reduce comparisons on the assumption that adding a nonnegative count never moves a pointer backwards. Second, on a 32-bit target the address computation can wrap: with `len` near `UINT32_MAX` the sum lands *below* `p` and the comparison with `end` succeeds. On a 64-bit host the same input is merely far above `end`, so host tests do not show the problem. (Also, `4 + len` could be computed in `uint32_t` in a rewritten form and wrap to a small value.)

```c
/* Precondition: p and end point into (or one past) one array, p <= end. */
int check(const uint8_t *p, const uint8_t *end, uint32_t len)
{
    size_t avail = (size_t)(end - p);
    if (avail < 4 || len > avail - 4)
        return -1;
    return 0;
}
```

`has_bytes` in `exercise_solutions.c` is the reusable core.

## 10. Validate a calibration blob

Constant: `HDR = 12` (4 + 2 + 2 + 4). `L` is the number of bytes actually loaded.

1. Reject if `L < HDR`. Only now may the header be read.
2. Assemble each field from bytes (no struct cast: alignment, padding, byte order).
3. Reject a wrong `magic`.
4. Reject `stride < 8`. This also rejects `stride == 0`, which step 7 divides by.
5. Apply a product limit to `count` (for example `count <= 256`) if the firmware copies entries into fixed storage.
6. Reject `data_offset < HDR` (entries overlapping the header) or `data_offset > L`. After this, `L - data_offset` cannot wrap.
7. Reject `count > (L - data_offset) / stride`. No multiplication is performed, so nothing can wrap. After this, `count * stride <= L - data_offset`, so later offsets `data_offset + i * stride` for `i < count` are all below `L` and fit in `size_t`.
8. Read entry `i` at `data_offset + (size_t)i * stride`. (`count * stride` with two `uint16_t` values would promote to `int` and could overflow, hence the cast and the division above.)

A checksum over the blob belongs after the bounds checks and before the data is used.

Tests: `L` = 0, 11, 12; wrong magic; `stride` 0, 7, 8, 65535; `count` 0, the maximum that exactly fits, one more, 65535; `data_offset` 11, 12, `L`, `L + 1`, `0xFFFFFFFF`; `count = stride = 65535` (the product overflows a signed 32-bit int); an exact-size heap buffer for every case so that ASan sees over-reads. Also decide and test whether `count == 0` is acceptable.

## 11. A float on the wire

Assumptions: `float` is 32 bits (checked with `_Static_assert`) and uses the IEEE 754 binary32 format with the same byte order as `uint32_t` (true on the targets in this book; not checked by the assertion). `memcpy` moves the representation between `float` and `uint32_t` without an aliasing violation; shifts then define the wire order independently of the host:

```c
memcpy(&bits, &value, sizeof bits);
for (unsigned i = 0; i < 4; i++)
    out[i] = (unsigned char)(bits >> (8u * i));
```

Loading reverses the steps. Convert each byte to `uint32_t` **before** shifting by 24. A numeric cast `(uint32_t)v` would be wrong: it converts the value, not the representation, and is undefined for negative numbers below -1.

## 12. Port it to an Arduino Uno

| Line | 32-bit `int` | 16-bit `int` | Repair |
|---|---|---|---|
| `200 * 200` | 40000 | **undefined**: 40000 exceeds 32767; the destination type is irrelevant | `UINT32_C(200) * 200` or `200UL * 200` |
| `(x + y) > 65000u` | `int` 70000, true | operands promote to `unsigned int`; sum wraps to 4464, **false** | `(uint32_t)x + y > 65000u` |
| `v << 8` | 65280 | `v` promotes to `int`; 65280 does not fit, **undefined** | `(uint16_t)((unsigned)v << 8)` |
| `1 << 20` | 1048576 | shift count exceeds the width, **undefined** | `UINT32_C(1) << 20` |
| `60 * 1000` | 60000 | **undefined** overflow in `int` | `UINT32_C(60) * 1000` |

The declarations of `x` and `y` are fine on both: `uint16_t` holds 60000. The pattern in every repair is the same: make an *operand* wide enough before the operator runs.
