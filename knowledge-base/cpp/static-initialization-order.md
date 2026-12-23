---
id: kb-static-initialization-order
title: "Static initialization order"
type: note
domain: cpp
tags: [cpp, initialization, startup]
difficulty: 3
status: draft
prerequisites: [kb-one-definition-rule]
next: [kb-cpp-in-embedded]
verified: false
updated: 2026-12-23
aliases: [static initialization order fiasco, SIOF, construct on first use]
sources: [tb-2-01-cpp-core-language, tb-2-08-cpp-for-embedded-systems]
---

# Static initialization order

Objects with static storage are first **statically initialized** (zero or constant values, fixed in the program image), then **dynamically initialized** (code runs, normally before `main`). Within one translation unit, ordered dynamic initialization follows definition order. **Across translation units the order is unspecified**, so a global whose constructor uses a global from another file may see it unconstructed. This is the "static initialization order fiasco".

```cpp
#include <string>
#include <vector>

struct Registry {
    std::vector<std::string> names;
};

// Fix 1: construct on first use. Initialized the first time control passes here.
Registry& registry() {
    static Registry r;          // thread-safe initialization since C++11
    return r;
}

struct Register {
    explicit Register(const char* n) { registry().names.emplace_back(n); }
};
static Register uart_entry{"uart"};   // safe from any translation unit

// Fix 2: constant initialization, checked by the compiler.
struct Limits { int max; constexpr explicit Limits(int m) : max(m) {} };
constinit Limits limits{8};
```

Preference order: no mutable globals; `constexpr` or `constinit`; construct on first use; an explicit `init()` sequence called from `main`.

Destruction runs in reverse order of construction completion, so a destructor that uses another static has the mirror-image problem.

## Pitfalls

- The bug changes with link order, so it appears after an unrelated build edit.
- Assuming file-name or include order determines initialization order.
- A function-local static that calls itself recursively during its own initialization: undefined behavior.
- In firmware, `-fno-threadsafe-statics` removes the guard: do not first-use such a static concurrently.
- Start-up code that never walks `.init_array` leaves dynamically initialized objects unconstructed.

## Related

- [[const-and-constexpr]]
- [[one-definition-rule]]
- [[startup-code]]
- [[cpp-in-embedded]]
- [[storage-duration]]
