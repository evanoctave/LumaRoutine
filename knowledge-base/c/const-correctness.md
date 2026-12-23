---
id: kb-const-correctness
title: "const correctness"
type: note
domain: c
tags: [const, qualifiers, api-design]
difficulty: 2
status: draft
prerequisites: [kb-pointer-arithmetic]
next: [kb-volatile-keyword]
verified: false
updated: 2026-12-23
aliases: [const qualifier, pointer to const]
sources: [tb-1-08-preprocessor-linkage-and-qualifiers, tb-1-12-defensive-c-and-coding-standards]
---

# const correctness

`const` says that an object may not be modified through this name. Const correctness means qualifying every pointer parameter that a function only reads, so the signature documents the data flow and the compiler rejects accidental writes. Read declarations right to left.

| Declaration | `p = q;` | `*p = 1;` |
|---|---|---|
| `int *p` | yes | yes |
| `const int *p` (same as `int const *p`) | yes | no |
| `int *const p` | no | yes |
| `const int *const p` | no | no |

```c
#include <stddef.h>
#include <stdint.h>

static const uint8_t ramp[4] = { 0, 64, 128, 192 };  /* read-only data */

/* Promises not to write through data. */
uint32_t checksum(const uint8_t *data, size_t len)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < len; ++i) {
        sum += data[i];
    }
    return sum;
}

uint32_t ramp_checksum(void)
{
    return checksum(ramp, sizeof ramp);
}
```

On a microcontroller with a typical linker script, file-scope `const` data is placed in `.rodata` in flash and costs no RAM. `const volatile` describes something the program must not write but which can change by itself, such as a read-only status register.

## Pitfalls

- Casting away `const` and writing. If the object was *defined* `const`, this is undefined behavior; on a microcontroller the write targets flash and may fault or be silently ignored.
- `typedef char *str_t; const str_t s;` makes a constant pointer (`char *const`), not a pointer to constant characters.
- Expecting `const` to mean immutable. A `const T *` can point at an object that other code modifies.
- In C, a `const int n = 8;` is not a constant expression: it cannot be a `case` label or size a static array. Use `enum` or `#define`. C++ differs.
- `int **` does not convert to `const int **`; allowing it would let a `const` object be modified without a cast.
- String literals have type `char[N]` in C, yet writing to them is undefined. Declare `const char *s = "..."`; `-Wwrite-strings` enforces it.
- At file scope, `const` in C still has external linkage (C++ gives internal linkage).

## Related

- [[volatile-keyword]] — the other common qualifier
- [[static-keyword]] — file-private constant tables
- [[sections-text-data-bss]] — where constant data is placed
- [[const-and-constexpr]] — the C++ rules
- [[restrict-keyword]] — a qualifier about overlap
