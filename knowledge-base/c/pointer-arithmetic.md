---
id: kb-pointer-arithmetic
title: "Pointer arithmetic"
type: note
domain: c
tags: [pointers, arrays, undefined-behavior]
difficulty: 2
status: draft
prerequisites: []
next: [kb-array-to-pointer-decay]
verified: false
updated: 2026-12-23
aliases: [ptrdiff_t, pointer subtraction]
sources: [tb-1-02-pointers-arrays-strings]
---

# Pointer arithmetic

Pointer arithmetic moves a pointer in units of the pointed-to type, not in bytes: `p + n` is the address of the element `n` places after `*p`. It is defined only inside one array object (a single non-array object counts as an array of length 1), plus the position one past the last element, which may be computed and compared but never dereferenced.

| Expression | Meaning |
|---|---|
| `p + n` | address + $n \times$ `sizeof *p` bytes |
| `p[n]` | exactly `*(p + n)` |
| `q - p` | number of elements between them, type `ptrdiff_t` (print with `%td`) |
| `p < q` | defined only for pointers into the same array (or members of the same struct) |

```c
#include <stddef.h>
#include <stdint.h>

/* Half-open range [p, end): end is one past the last element. */
uint32_t sum(const uint16_t *p, size_t n)
{
    uint32_t total = 0;
    for (const uint16_t *end = p + n; p != end; ++p) {
        total += *p;
    }
    return total;
}

/* Byte offsets need a character pointer, not the element type. */
const unsigned char *byte_at(const void *base, size_t offset)
{
    return (const unsigned char *)base + offset;
}
```

## Pitfalls

- Adding a byte offset to a typed pointer. `(uint32_t *)base + 4` is 16 bytes past `base`, not 4. This is the classic register-address bug.
- Bounds checks of the form `if (p + len > end)`. When `len` is too large, forming `p + len` is already undefined behavior, and the compiler may delete the check. Write `if (len > (size_t)(end - p))`.
- Walking backwards to "one before the start" (`for (p = a + n - 1; p >= a; --p)`). Position `a - 1` is undefined; loop with `p != a` and pre-decrement.
- Subtracting or ordering pointers from different objects (two separate `malloc` blocks, stack versus global). Convert to `uintptr_t` if you must compare raw addresses; the result is implementation-defined, not undefined.
- Arithmetic on `void *` is a GNU extension, rejected by `-Wpedantic`.
- Casting a byte pointer to `uint32_t *` at an odd offset: the result may be misaligned, and dereferencing it is undefined. Use `memcpy`.

## Related

- [[array-to-pointer-decay]] — why arrays can be used with pointer syntax
- [[void-pointers]] — untyped addresses have no element size
- [[strict-aliasing]] — limits on what a cast pointer may read
- [[alignment-requirements]] — why a computed address may not be dereferenceable
- [[undefined-behavior]] — what out-of-bounds arithmetic permits the compiler to do
