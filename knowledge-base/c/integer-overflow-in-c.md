---
id: kb-integer-overflow-in-c
title: "Integer overflow in C"
type: note
domain: c
tags: [c, integers, undefined-behavior, safety]
difficulty: 3
status: draft
prerequisites: [kb-signed-vs-unsigned-arithmetic]
next: [kb-undefined-behavior]
verified: false
updated: 2026-12-23
aliases: [signed overflow, wraparound]
sources: [tb-1-07-undefined-behavior-and-integer-rules, tb-1-12-defensive-c-and-coding-standards]
---

# Integer overflow in C

Integer overflow is a result that does not fit the type it is computed in. For signed types it is [[undefined-behavior]]; for unsigned types it wraps modulo $2^N$, which is defined but often still a bug (a too-small `malloc`, a passed bounds check).

The check must run **before** the operation, or use an operation that reports overflow. The compiler may delete an after-the-fact test such as `if (a + 100 < a)` because it is allowed to assume signed overflow never happens.

```c
#include <assert.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static bool add_int(int a, int b, int *out)
{
    if ((b > 0 && a > INT_MAX - b) || (b < 0 && a < INT_MIN - b))
        return false;
    *out = a + b;
    return true;
}

static bool mul_size(size_t a, size_t b, size_t *out)
{
    if (b != 0 && a > SIZE_MAX / b)
        return false;
    *out = a * b;
    return true;
}

int main(void)
{
    int s;
    size_t p;
    assert(!add_int(INT_MAX, 1, &s));
    assert(add_int(INT_MIN, INT_MAX, &s) && s == -1);
    assert(!mul_size(SIZE_MAX / 2, 3, &p));
    return 0;
}
```

Alternatives: GCC and Clang provide `__builtin_add_overflow`, `__builtin_sub_overflow` and `__builtin_mul_overflow`; C23 standardises the same idea as `ckd_add`, `ckd_sub`, `ckd_mul` in `<stdckdint.h>`. To find overflows at run time, build host tests with `-fsanitize=signed-integer-overflow` (part of `-fsanitize=undefined`).

## Pitfalls

- `INT_MIN / -1`, `-INT_MIN` and `abs(INT_MIN)` overflow. `INT_MIN % -1` is undefined too.
- `int mid = (lo + hi) / 2;` overflows for large indices. Use `lo + (hi - lo) / 2`.
- `int32_t us = seconds * 1000000;` overflows above 2147 seconds.
- `malloc(count * sizeof *p)` with untrusted `count` can wrap; check as above or use `calloc`.
- Assuming the hardware behaviour is the language behaviour: Arm `ADD` wraps, but the optimiser has already reasoned from the C rules.

## Related

- [[signed-vs-unsigned-arithmetic]]
- [[undefined-behavior]]
- [[integer-promotion]]
- [[malloc-free-rules]]
- [[snippet-saturating-add]]
