---
id: kb-array-to-pointer-decay
title: "Array-to-pointer decay"
type: note
domain: c
tags: [pointers, arrays, sizeof]
difficulty: 2
status: draft
prerequisites: [kb-pointer-arithmetic]
next: [kb-void-pointers]
verified: false
updated: 2026-12-23
aliases: [array decay]
sources: [tb-1-02-pointers-arrays-strings]
---

# Array-to-pointer decay

In most expressions, a value of array type is automatically converted to a pointer to its first element; the length is lost. This conversion is called decay. An array is not a pointer: it is a block of elements, and only the *use* of its name usually produces a pointer.

Decay does **not** happen when the array is the operand of `sizeof` or of unary `&`, or is a string literal initialising a `char` array.

For `int a[8];`

| Expression | Type | `sizeof` (with 4-byte `int`) |
|---|---|---|
| `a` (as operand of `sizeof`) | `int[8]` | 32 |
| `a + 0`, or `a` passed to a function | `int *` | size of a pointer |
| `&a` | `int (*)[8]` | size of a pointer; `&a + 1` skips 32 bytes |
| `&a[0]` | `int *` | size of a pointer |

A function parameter written `int a[]` or `int a[8]` is adjusted to `int *a`. Pass the length separately.

```c
#include <assert.h>
#include <stddef.h>

#define ARRAY_LEN(a) (sizeof (a) / sizeof (a)[0])

static void fill(int *dst, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        dst[i] = (int)i;
    }
}

int main(void)
{
    int a[8];
    fill(a, ARRAY_LEN(a));               /* a decays; length travels beside it */

    int grid[3][4] = {{0}};
    int (*row)[4] = grid;                /* decays to pointer to row, not int ** */
    assert(sizeof *row == 4 * sizeof(int));
    assert(a[7] == 7);
    return 0;
}
```

## Pitfalls

- `sizeof a / sizeof a[0]` on a parameter divides pointer size by element size. GCC 13 with `-Wall -Wextra` warns (`-Wsizeof-pointer-div`, `-Wsizeof-array-argument`), but `sizeof a` alone on a `T *` passed to `memset` or a loop bound can still slip through.
- Returning a local array returns the address of an object whose lifetime has ended.
- Declaring `extern char *name;` in one file when the definition is `char name[16];` in another. The two types are incompatible and the program reads the characters as an address.
- Passing `int grid[3][4]` to a function expecting `int **`. A two-dimensional array holds no row pointers.
- `char s[] = "hi";` is a writable 3-byte copy; `char *s = "hi";` points at a literal that must not be modified.

## Related

- [[pointer-arithmetic]] — what indexing on the decayed pointer does
- [[c-string-handling]] — strings are arrays that decay
- [[snippet-array-length-macro]] — a safer element-count macro
- [[extern-and-linkage]] — matching declarations across files
- [[flexible-array-members]] — arrays whose length is chosen at run time
