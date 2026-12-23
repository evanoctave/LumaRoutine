---
id: kb-flexible-array-members
title: "Flexible array members"
type: note
domain: c
tags: [structs, memory, allocation]
difficulty: 3
status: draft
prerequisites: [kb-malloc-free-rules]
next: [kb-memory-pools]
verified: false
updated: 2026-12-23
aliases: [FAM, variable-length struct]
sources: [tb-1-05-structs-unions-layout-endianness, tb-1-04-dynamic-memory-management]
---

# Flexible array members

A flexible array member (C99) is an incomplete array `type name[];` declared as the last member of a structure that has at least one other named member. It lets a fixed header and a variable-length payload sit in one contiguous block. `sizeof` the structure does not include the array (it may include padding before it), so the allocation must add the element storage.

```text
| len | data[0] data[1] ... data[len-1] |
  header            payload, one allocation, one free
```

```c
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct blob {
    size_t len;
    uint8_t data[];                      /* must be last */
};

struct blob *blob_new(const void *src, size_t len)
{
    if (len > SIZE_MAX - sizeof(struct blob)) {
        return NULL;
    }
    struct blob *b = malloc(sizeof *b + len);
    if (b == NULL) {
        return NULL;
    }
    b->len = len;
    if (len > 0) {
        memcpy(b->data, src, len);
    }
    return b;
}
```

| Versus | Flexible array member | `uint8_t *data` pointer |
|---|---|---|
| Allocations | one | two |
| Locality | header and data adjacent | extra indirection |
| Resize | reallocate the whole object | reallocate data only |

For elements larger than a byte, the size is `sizeof *p + count * sizeof p->data[0]`; check the multiplication for overflow.

## Pitfalls

- `malloc(sizeof *b)` alone: there is no room for even one element.
- Assigning one structure to another (`*a = *b`) copies only the header part, not the array.
- Such a structure may not be an element of an array or a member of another structure.
- The old "struct hack" `data[1]` or the GNU `data[0]` is not the same thing and confuses bounds checkers.
- Losing track of `len`; the language stores no size for the array.
- Casting a received byte buffer to this structure type invites alignment, padding and byte-order errors.
- C++ has no flexible array members; compilers accept them only as an extension.

## Related

- [[malloc-free-rules]] — allocation and size checks
- [[struct-padding-and-alignment]] — where the array starts
- [[array-to-pointer-decay]] — how data is used as a pointer
- [[memory-pools]] — storing variable-size objects without a heap
- [[serialization-and-byte-order]] — safe conversion from wire bytes
