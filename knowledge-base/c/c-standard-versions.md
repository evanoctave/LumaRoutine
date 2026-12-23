---
id: kb-c-standard-versions
title: "C standard versions"
type: note
domain: c
tags: [c, standards, toolchain]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [C99, C11, C17, C23]
sources: [tb-1-01-c-foundations-and-build-process, tb-1-12-defensive-c-and-coding-standards]
---

# C standard versions

C is defined by a series of ISO standards (ISO/IEC 9899). The compiler flag `-std=` selects one, and the macro `__STDC_VERSION__` reports which is in effect. State the version in every build: defaults differ between compilers and releases (GCC 15 moved its default from `gnu17` to `gnu23`).

| Version | `__STDC_VERSION__` | Notable additions |
|---|---|---|
| C89/C90 ("ANSI C") | not defined | prototypes, `void`, `const`, `volatile` |
| C99 | `199901L` | `<stdint.h>`, `_Bool`, `//` comments, declarations in loops, designated initializers, [[flexible-array-members]], `inline`, `restrict` |
| C11 | `201112L` | `_Static_assert`, `_Alignas`, `_Generic`, `_Atomic`, threads (optional), anonymous structs and unions |
| C17 | `201710L` | defect fixes only, no new features |
| C23 | `202311L` | `bool`, `true`, `false`, `static_assert` as keywords; `nullptr`; `constexpr` objects; `typeof`; `0b` literals and `'` digit separators; double-square-bracket attributes; `<stdckdint.h>`; `#embed`; two's complement required; `f()` means `f(void)` |

`-std=c11` requests ISO C; `-std=gnu11` adds GNU extensions. Add `-Wpedantic` to be told about extensions. Strict `-std=c11` also hides POSIX declarations from the system headers until you define a feature-test macro such as `_POSIX_C_SOURCE`.

```c
#include <stdio.h>

#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 201112L
#error "C11 or later required"
#endif

int main(void)
{
    printf("%ld\n", (long)__STDC_VERSION__);
    return 0;
}
```

Built with `-std=c11`, this prints `201112`.

## Pitfalls

- Writing `int f();` to mean "no arguments" before C23: it declares a function with unspecified parameters, so wrong calls compile. Write `int f(void);`.
- Including `<assert.h>` is needed for the lowercase `static_assert` spelling before C23.
- Assuming the embedded toolchain or a coding standard such as MISRA C accepts the newest version. Check the project's compiler release.
- Using C23 features because the host compiler's default allowed them.
- Treating C as a subset of C++: they differ, for example on [[unions-and-type-punning]] and `void *` conversion.

## Related

- [[implementation-defined-behavior]]
- [[designated-initializers]]
- [[restrict-keyword]]
- [[inline-functions-c]]
- [[sheet-gcc-flags]]
