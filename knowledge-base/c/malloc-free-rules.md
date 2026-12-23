---
id: kb-malloc-free-rules
title: "malloc and free rules"
type: note
domain: c
tags: [memory, heap, allocation]
difficulty: 2
status: draft
prerequisites: [kb-storage-duration]
next: [kb-flexible-array-members]
verified: false
updated: 2026-12-23
aliases: [malloc, calloc, realloc, dynamic memory]
sources: [tb-1-04-dynamic-memory-management, tb-1-12-defensive-c-and-coding-standards]
---

# malloc and free rules

`malloc`, `calloc` and `realloc` hand out heap blocks that live until `free`. Each successful allocation needs exactly one owner and exactly one `free`; the allocator tracks nothing about who holds the pointer.

| Call | Behaviour to remember |
|---|---|
| `malloc(n)` | contents indeterminate; returns `NULL` on failure |
| `calloc(count, size)` | zeroed; use for arrays so the multiplication is not yours |
| `realloc(p, n)` | may move; on failure returns `NULL` and **`p` stays valid** |
| `free(p)` | `free(NULL)` does nothing; `p` is dangling afterwards |
| `malloc(0)` | implementation-defined: `NULL` or a unique pointer |
| `realloc(p, 0)` | do not use; undefined in C23 |

```c
#include <stdint.h>
#include <stdlib.h>

/* Grow *arr to new_count elements. Returns 0, or -1 leaving *arr intact. */
int grow(uint32_t **arr, size_t new_count)
{
    if (new_count == 0 || new_count > SIZE_MAX / sizeof **arr) {
        return -1;
    }
    uint32_t *tmp = realloc(*arr, new_count * sizeof **arr);
    if (tmp == NULL) {
        return -1;
    }
    *arr = tmp;
    return 0;
}
```

Write `sizeof *ptr` rather than `sizeof(type)` so the size follows the declaration. State in each interface who frees: "caller owns the result".

## Pitfalls

- `p = realloc(p, n);` leaks the old block when it fails.
- Use after free, double free, and freeing a pointer that was not returned by the allocator (a stack array, or `p + 1`).
- Keeping other pointers into a block across a `realloc` that moved it.
- `count * size` wrapping around, giving a short block followed by a long write.
- `malloc(strlen(s))` without the `+ 1` for the terminator.
- Error paths that return early without freeing. One `goto cleanup` exit keeps this manageable.
- Calling the allocator from an interrupt handler, or relying on it in long-running firmware without considering fragmentation and worst-case timing. Prefer static buffers or fixed-size pools.

Investigate with `-fsanitize=address,undefined` or Valgrind.

## Related

- [[storage-duration]] — allocated lifetime versus the others
- [[memory-pools]] — deterministic alternative for firmware
- [[flexible-array-members]] — one allocation for header plus data
- [[sanitizers]] — detecting misuse
- [[procedure-find-memory-leak]] — tracking down leaks
- [[raii]] — how C++ automates ownership
