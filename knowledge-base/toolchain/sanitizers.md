---
id: kb-sanitizers
title: "Sanitizers"
type: note
domain: toolchain
tags: [toolchain, gcc, clang, debugging, memory]
difficulty: 2
status: draft
prerequisites: [kb-gcc-warning-flags]
next: [kb-address-sanitizer-output]
verified: false
updated: 2026-12-23
aliases: ["ASan", "UBSan", "TSan"]
sources: [tb-3-09-debugging-tools-and-methodology, tb-1-07-undefined-behavior-and-integer-rules]
---

# Sanitizers

Sanitizers are compiler instrumentation that detects bugs while the program runs and prints where they happened. They only see code paths you execute, so pair them with tests.

| Flag | Name | Finds |
|---|---|---|
| `-fsanitize=address` | AddressSanitizer (ASan) | out-of-bounds, use-after-free, double free |
| `-fsanitize=undefined` | UndefinedBehaviorSanitizer (UBSan) | signed overflow, bad shifts, misalignment, null use |
| `-fsanitize=thread` | ThreadSanitizer (TSan) | data races |
| `-fsanitize=memory` | MemorySanitizer (Clang, Linux) | reads of uninitialised memory |
| `-fsanitize=leak` | LeakSanitizer | leaks (with ASan on Linux; not on Apple Silicon macOS) |

```sh
gcc -std=c11 -g -O1 -fno-omit-frame-pointer \
    -fsanitize=address,undefined -fno-sanitize-recover=all bug.c -o bug
./bug
```

Pass the flag to **both** compile and link. ASan and TSan cannot be combined.

A bug for it to catch:

```c
#include <stdlib.h>

int main(void)
{
    int *p = malloc(4 * sizeof *p);
    if (p == NULL)
        return 1;
    free(p);
    p[0] = 1;            /* use-after-free: ASan stops here (GCC 13 also warns) */
    return 0;
}
```

## Pitfalls

- UBSan by default prints and continues, and the exit status can still be 0. `-fno-sanitize-recover=all` makes tests fail.
- A clean run is not proof of correctness, only of the inputs you tried.
- They need a run-time library and, for ASan and TSan, a large shadow memory, so they do not run on a microcontroller. Test portable firmware logic on the host; `-fsanitize=undefined -fsanitize-trap=all` (spelled `-fsanitize-undefined-trap-on-error` on older GCC) is possible on target.
- ASan and Valgrind should not be used together.
- Do not ship sanitizer builds; they change memory use and timing.

## Related

- [[address-sanitizer-output]]
- [[thread-sanitizer-output]]
- [[undefined-behavior]]
- [[valgrind-memcheck]]
- [[memory-corruption-symptoms]]
- [[firmware-testing-strategies]]
