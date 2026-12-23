---
id: kb-strict-aliasing
title: "Strict aliasing"
type: note
domain: c
tags: [c, undefined-behavior, pointers, optimisation]
difficulty: 4
status: draft
prerequisites: [kb-undefined-behavior]
next: [kb-unions-and-type-punning]
verified: false
updated: 2026-12-23
aliases: [effective type, aliasing rule]
sources: [tb-1-07-undefined-behavior-and-integer-rules, tb-1-05-structs-unions-layout-endianness]
---

# Strict aliasing

The strict aliasing rule says an object may only be accessed through an lvalue of a compatible type (its *effective type*). The compiler therefore assumes that pointers to unrelated types, say `uint32_t *` and `float *`, never point to the same object, and it may cache or reorder accesses on that basis. GCC applies this at `-O2` and above (`-fstrict-aliasing`).

Allowed ways to access an object of type `T`:

| Access type | Allowed |
|---|---|
| `T`, `const T`, `volatile T` | yes |
| signed or unsigned counterpart of `T` | yes |
| a struct or union that has a `T` member | yes |
| `char`, `signed char`, `unsigned char` | yes, for any object |
| anything else | no |

The character-type exception works one way only: any object may be read as bytes, but a `uint8_t` array may **not** be read through a `uint32_t *`. (`uint8_t` is `unsigned char` on mainstream toolchains.)

```c
#include <assert.h>
#include <stdint.h>
#include <string.h>

/* wrong: return *(const uint32_t *)buf;   aliasing and alignment UB */
static uint32_t load_u32(const uint8_t *buf)
{
    uint32_t v;
    memcpy(&v, buf, sizeof v);      /* host byte order */
    return v;
}

int main(void)
{
    uint8_t raw[5] = {0, 0xAA, 0xAA, 0xAA, 0xAA};
    assert(load_u32(raw + 1) == 0xAAAAAAAAu);
    return 0;
}
```

Compilers normally turn a small fixed-size `memcpy` into a single load where the target allows it, so the safe form usually costs nothing when optimising.

## Pitfalls

- Casting a receive buffer to a struct pointer to "parse" it: aliasing, alignment and [[endianness]] problems at once. Assemble fields from bytes.
- Believing a cast through `void *` removes the problem. The rule is about the access, not the pointer's history.
- Relying on `-Wstrict-aliasing` to find violations: it catches only some.
- `-fno-strict-aliasing` (used by the Linux kernel) is a project-wide dialect choice, not a fix for portable code.

## Related

- [[unions-and-type-punning]]
- [[undefined-behavior]]
- [[memcpy-vs-memmove]]
- [[restrict-keyword]]
- [[void-pointers]]
- [[snippet-read-le-be-integers]]
