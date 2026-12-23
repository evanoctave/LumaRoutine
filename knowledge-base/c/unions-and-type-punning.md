---
id: kb-unions-and-type-punning
title: "Unions and type punning"
type: note
domain: c
tags: [c, unions, memory-layout]
difficulty: 3
status: draft
prerequisites: [kb-strict-aliasing]
next: [kb-endianness]
verified: false
updated: 2026-12-23
aliases: [type punning, tagged union]
sources: [tb-1-05-structs-unions-layout-endianness]
---

# Unions and type punning

A union is an object whose members all start at the same address and share storage; its size is at least that of the largest member. Type punning means reading the bytes of one type as another type. In C, storing one union member and reading a different one reinterprets those bytes (C11 footnote to section 6.5.2.3). In C++ the same read is [[undefined-behavior]]; use `std::memcpy` or C++20 `std::bit_cast` there.

Two uses:

- **Variant storage**: one of several types at a time, with a tag saying which.
- **Representation access**: view a `float` as its bits.

```c
#include <assert.h>
#include <stdint.h>

static_assert(sizeof(float) == sizeof(uint32_t), "32-bit float");

static uint32_t float_bits(float f)
{
    union { float f; uint32_t u; } pun = { .f = f };
    return pun.u;
}

enum kind { K_INT, K_FLOAT };
struct value {
    enum kind tag;
    union { int32_t i; float f; } as;
};

int main(void)
{
    struct value v = { .tag = K_FLOAT, .as = { .f = 1.0f } };
    assert(v.tag == K_FLOAT);
    assert(float_bits(v.as.f) == UINT32_C(0x3F800000));
    return 0;
}
```

The constant assumes IEEE 754 single precision. `memcpy` does the same job and is valid in both C and C++.

## Pitfalls

- Reading a member without checking the tag, or updating the value and forgetting the tag.
- Punning through pointer casts (`*(uint32_t *)&f`) instead of a union object: that violates [[strict-aliasing]].
- Taking `&pun.u` and `&pun.f` and using the two pointers separately: the union permission applies to access through the union.
- Using a `union { uint32_t word; uint8_t byte[4]; }` to build messages: `byte[0]` depends on [[endianness]].
- Writing a smaller member and then reading a larger one: the extra bytes are unspecified.
- Copying this idiom into C++ code because the compiler happened to accept it.

## Related

- [[strict-aliasing]]
- [[endianness]]
- [[struct-padding-and-alignment]]
- [[ieee-754-floating-point]]
- [[type-erasure]]
