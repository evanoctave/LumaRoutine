---
id: kb-inline-functions-c
title: "Inline functions in C"
type: note
domain: c
tags: [inline, linkage, optimization]
difficulty: 3
status: draft
prerequisites: [kb-static-keyword, kb-extern-and-linkage]
next: [kb-link-time-optimization]
verified: false
updated: 2026-12-23
aliases: [static inline, extern inline]
sources: [tb-1-08-preprocessor-linkage-and-qualifiers]
---

# Inline functions in C

`inline` suggests that calls be expanded in place; the compiler is free to ignore it, and may inline functions without it. Its firm effect in C is on **linkage**: it allows a function body to live in a header. For almost all code, write `static inline` in the header.

C99 and later rules (they differ from C++ and from the old `-std=gnu89` behaviour):

| Declaration | External definition emitted here? |
|---|---|
| `static inline` | no; each file has its own private copy if needed |
| `inline` only (no `extern` anywhere in the file) | no; this body is used only for inlining |
| `inline` definition plus `extern inline` (or plain `extern`) declaration in one `.c` | yes, in that file |

```c
#include <stdint.h>

/* Header-style helper: typed, evaluates its argument once. */
static inline uint32_t bit_mask(unsigned n)
{
    return n < 32u ? UINT32_C(1) << n : 0u;
}

uint32_t two_bits(unsigned a, unsigned b)
{
    return bit_mask(a) | bit_mask(b);
}
```

| Compared with a macro | `static inline` function |
|---|---|
| Argument types checked | yes |
| Arguments evaluated | exactly once |
| Can be stepped into and have its address taken | yes |
| Works on any type, or pastes tokens | no |

GCC and Clang offer `__attribute__((always_inline))` when inlining is required, for example in a timing-sensitive register helper.

## Pitfalls

- A header with plain `inline` and no external definition: `undefined reference` at `-O0`, yet it links at `-O2` because every call was inlined.
- Expecting `inline` to speed things up. Measure; extra code can hurt the instruction cache and flash size.
- A non-static inline function may not define a modifiable `static` local or refer to internal-linkage names.
- Setting a breakpoint in an inlined function behaves oddly in optimised builds.
- Calls across files are not inlined from a `.c` definition unless link-time optimisation is on.

## Related

- [[c-preprocessor-macros]] — what inline functions replace
- [[static-keyword]] — internal linkage
- [[extern-and-linkage]] — external definitions
- [[link-time-optimization]] — inlining across files
- [[compiler-attributes]] — always_inline and related
- [[one-definition-rule]] — the C++ model
