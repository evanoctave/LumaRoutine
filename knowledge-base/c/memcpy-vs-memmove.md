---
id: kb-memcpy-vs-memmove
title: "memcpy versus memmove"
type: note
domain: c
tags: [memory, stdlib, undefined-behavior]
difficulty: 2
status: draft
prerequisites: [kb-pointer-arithmetic]
next: [kb-c-string-handling]
verified: false
updated: 2026-12-23
aliases: [memcpy, memmove, overlapping copy]
sources: [tb-1-02-pointers-arrays-strings]
---

# memcpy versus memmove

Both copy `n` bytes from `src` to `dst`. `memcpy` requires that the two regions do not overlap; `memmove` works when they do, behaving as if the source were first copied to a temporary. Overlapping `memcpy` is undefined behavior, even if it happens to work today.

| Situation | Use |
|---|---|
| Distinct buffers | `memcpy` |
| Shifting data inside one buffer (removing a consumed prefix, inserting) | `memmove` |
| Cannot prove the regions are distinct | `memmove` |
| Reinterpreting bytes as another type, unaligned loads | `memcpy` |

```c
#include <assert.h>
#include <stdint.h>
#include <string.h>

int main(void)
{
    char buf[] = "abcdef";
    memmove(buf, buf + 2, strlen(buf + 2) + 1);   /* overlap: memmove */
    assert(strcmp(buf, "cdef") == 0);

    const uint8_t raw[5] = { 0, 1, 1, 1, 1 };
    uint32_t v;
    memcpy(&v, raw + 1, sizeof v);                /* safe unaligned load */
    assert(v == 0x01010101u);
    return 0;
}
```

Compilers recognise small fixed-size `memcpy` calls and typically emit plain load and store instructions, so the type-punning idiom is cheap; check the disassembly for your target.

## Pitfalls

- Using `memcpy` to delete the first bytes of a receive buffer. The result depends on the library's copy direction.
- Passing element counts instead of byte counts: use `count * sizeof *dst`.
- `sizeof` of a pointer instead of the buffer it points to.
- `memcpy` of a multi-byte value keeps the host byte order; it does not convert a wire format.
- Passing `NULL` with `n == 0` is still undefined under C11 and C17. Guard empty buffers.
- Copying a whole struct to a wire or file format carries padding bytes and compiler-specific layout.
- Using either on `volatile` registers: the access width and order are not controlled, and the qualifier is discarded.

## Related

- [[restrict-keyword]] — how the no-overlap rule is declared
- [[strict-aliasing]] — why memcpy is the portable type pun
- [[endianness]] — byte order is not handled for you
- [[struct-padding-and-alignment]] — hidden bytes in structs
- [[ring-buffer]] — avoids shifting data at all
- [[c-string-handling]] — string-aware copying
