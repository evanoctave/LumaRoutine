---
id: kb-restrict-keyword
title: "The restrict qualifier"
type: note
domain: c
tags: [restrict, aliasing, optimization]
difficulty: 4
status: draft
prerequisites: [kb-const-correctness, kb-pointer-arithmetic]
next: [kb-memcpy-vs-memmove]
verified: false
updated: 2026-12-23
aliases: [restrict, C99 restrict]
sources: [tb-1-08-preprocessor-linkage-and-qualifiers]
---

# The restrict qualifier

`restrict` (C99) is a promise from the programmer: during the lifetime of this pointer, if the object it reaches is modified, it is accessed only through this pointer or pointers derived from it. The compiler may then assume no overlap, keep values in registers and vectorise loops. It is not checked; breaking the promise is undefined behavior.

```c
#include <stddef.h>

/* out, a and b must not overlap where anything is written. */
void vec_add(float *restrict out, const float *restrict a,
             const float *restrict b, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        out[i] = a[i] + b[i];
    }
}
```

Without the qualifiers, the compiler must allow for `out + 1 == a`, where each store changes a later load; it then reloads each time or emits a run-time overlap check.

| Call | Valid? |
|---|---|
| `vec_add(x, y, z, n)` with three distinct arrays | yes |
| `vec_add(x, y, y, n)` | yes: `y` is only read |
| `vec_add(x, x, y, n)` | no: `x` is written and read through two restrict pointers |

The standard library uses it to state contracts: `memcpy` and `snprintf` take `restrict` parameters, `memmove` does not.

`const T *` alone does not give the same guarantee, because the object may still be changed through another pointer. C++ has no `restrict`; GCC and Clang accept `__restrict__` as an extension.

## Pitfalls

- Adding it for speed without an overlap contract in the header comment. Callers cannot know what they promised.
- In-place calls (`filter(buf, buf, n)`) on a function with restrict parameters. They often work at `-O0` and corrupt data at `-O2`.
- Assuming the compiler warns about violations. GCC's `-Wrestrict` catches only obvious cases.
- Expecting it to silence strict-aliasing problems. Type-based aliasing and `restrict` are separate rules.
- Adding it everywhere. Measure or inspect the generated code; on simple scalar code it often changes nothing.

## Related

- [[memcpy-vs-memmove]] — the standard example of the contract
- [[strict-aliasing]] — the type-based aliasing rules
- [[const-correctness]] — what const does and does not promise
- [[undefined-behavior]] — consequence of a false promise
- [[optimization-levels]] — where the difference appears
