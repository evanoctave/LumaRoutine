---
id: kb-secure-coding-in-c
title: "Secure coding in C"
type: note
domain: security
tags: [security, c, defensive]
difficulty: 3
status: draft
prerequisites: [kb-memory-safety-vulnerabilities, kb-input-validation]
next: []
verified: false
updated: 2026-12-23
aliases: [CERT C, defensive C]
sources: [tb-1-12-defensive-c-and-coding-standards, tb-1-07-undefined-behavior-and-integer-rules]
---

# Secure coding in C

Secure coding in C is a set of habits that keep lengths, lifetimes and integer conversions correct even when input is hostile. The SEI CERT C Coding Standard is the reference rule set; MISRA C ([[misra-c-overview]]) overlaps with it for embedded work.

| Rule | Instead of | Do |
|---|---|---|
| Carry the capacity with every buffer | `f(char *dst)` | `f(char *dst, size_t cap)` |
| Bounded formatting, check truncation | `sprintf`, `strcpy` | `snprintf` and test `ret < 0 \|\| (size_t)ret >= cap` |
| Constant format strings | `printf(msg)` | `printf("%s", msg)` |
| Check size arithmetic first | `malloc(n * sizeof *p)` | test `n > SIZE_MAX / sizeof *p` |
| Clear ownership | free in several places | one owner; set pointer to `NULL` after `free` |
| Check every error return | ignore | handle or propagate ([[errno-and-error-returns]]) |

Wiping a secret: the compiler may delete a `memset` on a buffer that is never read again. A volatile write loop is a common portable measure (not a formal guarantee); use `explicit_bzero` or your library's zeroise function where available.

```c
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

void secure_wipe(void *p, size_t n)
{
    volatile unsigned char *v = p;
    while (n--) {
        *v++ = 0;
    }
}

void *alloc_array(size_t count, size_t size)
{
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;                /* product would wrap */
    }
    return malloc(count * size);
}
```

Build with `-Wall -Wextra -Wconversion -Wshadow`, run tests under [[sanitizers]], fuzz parsers, and add [[static-analysis-tools]] to [[continuous-integration]].

## Pitfalls

- Casting to silence a conversion warning without proving the value fits.
- Testing for signed overflow after it happened; the compiler may remove the test ([[undefined-behavior]]).
- `strncat` size argument: it is the remaining space minus the terminator, not the buffer size.
- Secrets copied into other buffers, registers or logs that the wipe never reaches.

## Related

- [[memory-safety-vulnerabilities]]
- [[input-validation]]
- [[c-string-handling]]
- [[malloc-free-rules]]
- [[snippet-safe-string-copy]]
- [[procedure-code-review-checklist]]
