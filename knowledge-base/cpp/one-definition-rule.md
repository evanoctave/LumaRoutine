---
id: kb-one-definition-rule
title: "One definition rule (ODR)"
type: note
domain: cpp
tags: [cpp, linking, odr]
difficulty: 3
status: draft
prerequisites: []
next: [kb-static-initialization-order]
verified: false
updated: 2026-12-23
aliases: [ODR, inline variables, anonymous namespace]
sources: [tb-2-01-cpp-core-language, tb-3-07-linkers-loaders-and-object-files]
---

# One definition rule (ODR)

The one definition rule says: within one translation unit (a `.cpp` file after preprocessing) a variable, function or type may be defined only once; across the whole program a non-inline function or variable that is used must have **exactly one** definition. Classes, templates, `inline` functions and `inline` variables may be defined in several translation units only if every definition is the same token sequence with the same meaning.

| Put in a header | Result |
|---|---|
| declaration (`int f(int);`, `extern int g;`) | fine |
| class definition, template | fine (include guard needed) |
| `int f(int x) { return x; }` | "multiple definition" at link |
| `inline int f(int x) { ... }` | fine |
| `int g = 0;` | "multiple definition" |
| `inline int g = 0;` (C++17) | one shared object |
| `static int g = 0;` | a separate copy per `.cpp` |

```cpp
#pragma once

extern int error_count;                 // defined in exactly one .cpp
inline int retry_limit = 3;             // one object, header-defined
inline int twice(int x) { return 2 * x; }

struct Config {
    static constexpr int size = 16;     // implicitly inline
    int get() const { return size; }    // defined in class: implicitly inline
};

namespace {                             // internal linkage; belongs in a .cpp
    int private_state = 0;
}
inline int peek() { return private_state; }  // ODR hazard if this were a shared header
```

Here `inline` means "multiple identical definitions are allowed", not "please inline the call".

Violations across translation units need **no diagnostic**: the linker silently keeps one copy. `g++ -flto -Wodr` can report some type mismatches.

## Pitfalls

- Two unrelated `struct Node` helpers in different `.cpp` files: put them in anonymous namespaces.
- A class layout that depends on a macro defined differently per file (`#ifdef DEBUG` member).
- An `inline` function that uses a `static` or anonymous-namespace entity from the header, as in `peek` above.
- A full function template specialization in a header without `inline`.

## Related

- [[extern-and-linkage]]
- [[inline-functions-c]]
- [[templates-basics]]
- [[static-initialization-order]]
- [[link-time-optimization]]
- [[procedure-debug-linker-errors]]
