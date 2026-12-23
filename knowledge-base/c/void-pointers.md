---
id: kb-void-pointers
title: "Void pointers"
type: note
domain: c
tags: [pointers, generic-programming]
difficulty: 2
status: draft
prerequisites: [kb-pointer-arithmetic]
next: [kb-function-pointers]
verified: false
updated: 2026-12-23
aliases: [void *, generic pointer]
sources: [tb-1-02-pointers-arrays-strings, tb-1-09-function-pointers-callbacks-state-machines]
---

# Void pointers

`void *` is a pointer to an object of unspecified type. Any object pointer converts to it and back implicitly, and the round trip yields the original pointer. It carries no type, size or length, so it cannot be dereferenced or used in arithmetic; the caller and callee must agree on what it points at by some other means.

| Operation | `void *` | `unsigned char *` |
|---|---|---|
| Dereference | no | yes, reads one byte |
| Arithmetic | no (GNU extension only) | yes, in bytes |
| Implicit conversion from any object pointer | yes | no, cast required |
| Typical use | generic interfaces | looking at an object's bytes |

```c
#include <assert.h>
#include <stdlib.h>

static int cmp_int(const void *a, const void *b)
{
    int x = *(const int *)a;
    int y = *(const int *)b;
    return (x > y) - (x < y);    /* x - y can overflow */
}

int main(void)
{
    int v[] = { 3, -1, 2 };
    qsort(v, sizeof v / sizeof v[0], sizeof v[0], cmp_int);
    assert(v[0] == -1 && v[2] == 3);
    return 0;
}
```

A generic container needs the element size passed alongside the pointer, as `qsort` does. In C, do not cast the result of `malloc`; in C++ the conversion from `void *` must be explicit.

## Pitfalls

- Converting back to the wrong type. The compiler cannot check it; the access then breaks aliasing or alignment rules.
- `void **` is not a generic "pointer to any pointer". Passing `(void **)&int_ptr` to a function that stores through it is undefined behavior; use a temporary `void *` and assign.
- Losing `const`: a `const T *` converts to `const void *`, not `void *`. Keep the qualifier through the interface.
- Using `void *` for an opaque handle, so that any pointer is accepted. An incomplete type (`struct uart;`) gives the same hiding with type checking.
- Storing an integer in a `void *` by casting. The conversion is implementation-defined; pass a pointer to the integer, or use `uintptr_t` deliberately.

## Related

- [[pointer-arithmetic]] — byte versus element offsets
- [[function-pointers]] — context arguments for callbacks
- [[opaque-pointers-and-encapsulation]] — typed alternative to void handles
- [[strict-aliasing]] — which types may access an object
- [[malloc-free-rules]] — the allocator returns void pointers
