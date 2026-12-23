---
id: kb-c-string-handling
title: "C string handling"
type: note
domain: c
tags: [strings, buffers, security]
difficulty: 2
status: draft
prerequisites: [kb-array-to-pointer-decay]
next: [kb-input-validation]
verified: false
updated: 2026-12-23
aliases: [strings, strncpy, snprintf]
sources: [tb-1-02-pointers-arrays-strings, tb-1-12-defensive-c-and-coding-standards]
---

# C string handling

A C string is an array of `char` ending in a zero byte (`'\0'`). Its length is found by scanning, and nothing records the buffer's capacity, so every function that writes a string must be told the size and must leave room for the terminator: capacity $\geq$ `strlen(s) + 1`.

| Function | Behaviour |
|---|---|
| `strlen(s)` | bytes before the terminator; O(n) |
| `strcpy`, `strcat`, `sprintf` | unbounded; only with a proven size |
| `strncpy(d, s, n)` | **no terminator** if `strlen(s) >= n`; zero-pads otherwise |
| `strncat(d, s, n)` | `n` limits characters appended, not the size of `d` |
| `snprintf(d, n, ...)` | terminates if `n > 0`; returns the length it *wanted* to write |
| `strlcpy` | BSD and glibc 2.38+, not ISO C |

```c
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* False on truncation or error; dst is terminated if cap > 0. */
static bool copy_str(char *dst, size_t cap, const char *src)
{
    int n = snprintf(dst, cap, "%s", src);
    return n >= 0 && (size_t)n < cap;
}

int main(void)
{
    char small[4];
    assert(copy_str(small, sizeof small, "abc"));
    assert(!copy_str(small, sizeof small, "abcd"));
    assert(strcmp(small, "abc") == 0);
    return 0;
}
```

## Pitfalls

- Off by one: a 4-character word needs 5 bytes.
- Treating received bytes as a string. Serial or socket data is not terminated and may contain zeros; track the length and use `memcpy`.
- Ignoring `snprintf`'s return value, or using it as an offset (`off += n`) without first checking that it fit.
- `printf(user_text)` lets the input act as a format string. Write `printf("%s", user_text)`.
- Comparing with `==`, which compares addresses. Use `strcmp` and test against 0.
- `strtok` modifies its input and keeps hidden state.
- Passing a negative `char` to `isdigit` or `toupper` is undefined; cast to `unsigned char`.
- `atoi` cannot report errors; use `strtol`.

## Related

- [[array-to-pointer-decay]] — why the capacity is lost in calls
- [[memcpy-vs-memmove]] — length-counted copies
- [[snippet-safe-string-copy]] — reusable bounded copy
- [[input-validation]] — checking untrusted text
- [[memory-safety-vulnerabilities]] — what overflows lead to
- [[errno-and-error-returns]] — strtol error handling
