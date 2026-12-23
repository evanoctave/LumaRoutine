---
id: kb-memory-safety-vulnerabilities
title: "Memory safety vulnerabilities"
type: note
domain: security
tags: [security, memory-safety, c, cpp]
difficulty: 3
status: draft
prerequisites: [kb-undefined-behavior]
next: [kb-exploit-mitigations, kb-secure-coding-in-c]
verified: false
updated: 2026-12-23
aliases: [memory corruption, buffer overflow]
sources: [tb-1-07-undefined-behavior-and-integer-rules, tb-1-12-defensive-c-and-coding-standards]
---

# Memory safety vulnerabilities

A memory safety vulnerability is a bug that lets a program read or write memory outside the object it was meant to use, or after that object's lifetime ended. In C and C++ these are [[undefined-behavior]]; when an attacker controls the input, they can become information leaks or arbitrary code execution.

| Class | Cause | Typical effect |
|---|---|---|
| Stack buffer overflow | Unbounded copy into a local array | Overwrites saved return address |
| Heap overflow | Wrong size at allocation or copy | Corrupts neighbours or allocator metadata |
| Over-read | Trusting a length field | Leaks secrets |
| Use-after-free | Dangling pointer used | Attacker-chosen data read as a live object |
| Double free | Ownership unclear | Allocator corruption |
| Integer overflow or truncation | `count * size` wraps | Small buffer, large write |
| Uninitialised read | Missing initialiser | Leaks stale data |
| Format string | `printf(user_text)` | Memory read and write |

The classic over-read: the peer says how long its data is, and the code believes it.

```c
#include <stddef.h>
#include <string.h>

/* Echo `claimed` bytes of a request. Returns bytes copied, 0 if refused. */
size_t echo(unsigned char *out, size_t out_cap,
            const unsigned char *in, size_t in_len, size_t claimed)
{
    if (claimed > in_len || claimed > out_cap) {  /* omit this: over-read */
        return 0;
    }
    if (claimed != 0) {
        memcpy(out, in, claimed);
    }
    return claimed;
}
```

Find them with compiler warnings, [[sanitizers]] (AddressSanitizer and UndefinedBehaviorSanitizer on the host), fuzzing and [[static-analysis-tools]].

## Pitfalls

- Believing `strncpy` is safe: it may leave the destination without a terminator ([[c-string-handling]]).
- Believing no operating system means no risk. On a bare-metal microcontroller an overflow can still overwrite a return address, and nothing may trap it.
- Using `gets` (removed in C11) or `sprintf`/`strcpy` with external data.
- Fixing the crash site instead of the earlier write that corrupted memory ([[memory-corruption-symptoms]]).

## Related

- [[exploit-mitigations]]
- [[secure-coding-in-c]]
- [[input-validation]]
- [[integer-overflow-in-c]]
- [[sanitizers]]
- [[address-sanitizer-output]]
