---
id: kb-lambda-expressions
title: "Lambda expressions"
type: note
domain: cpp
tags: [cpp, lambda, callbacks]
difficulty: 2
status: draft
prerequisites: []
next: [kb-templates-basics]
verified: false
updated: 2026-12-23
aliases: [lambda, closure, capture]
sources: [tb-2-01-cpp-core-language]
---

# Lambda expressions

A lambda expression creates an unnamed function object (a closure) of a unique class type. Captures become its members and the body becomes its `operator()`, which is `const` unless the lambda is `mutable`.

```
[captures](parameters) specifiers -> return_type { body }
```

| Capture | Meaning |
|---|---|
| `[]` | nothing; convertible to a plain function pointer |
| `[x]` / `[&x]` | copy / reference of `x` |
| `[=]` / `[&]` | copy / reference of whatever the body uses |
| `[this]` / `[*this]` | the pointer / a copy of the object |
| `[n = std::move(v)]` | init-capture (move into the closure) |

```cpp
#include <algorithm>
#include <memory>
#include <vector>

extern "C" void c_register(void (*cb)(void* ctx), void* ctx);

struct Counter { int n = 0; };

void demo(std::vector<int>& v, Counter& c) {
    int limit = 10;
    std::erase_if(v, [limit](int x) { return x > limit; });
    std::sort(v.begin(), v.end(), [](int a, int b) { return a > b; });

    c_register([](void* p) { ++static_cast<Counter*>(p)->n; }, &c);

    auto owner = [p = std::make_unique<int>(5)] { return *p; };  // move-only closure
    (void)owner();
}
```

Store a lambda with `auto` or a template parameter (no overhead, inlinable). `std::function` type-erases it, can allocate, and requires a copyable target.

## Pitfalls

- Returning or storing a lambda that captured locals by reference: dangling.
- `[=]` inside a member function captures `this` implicitly (deprecated since C++20), so members are reached by pointer, not copied.
- A capturing lambda cannot become a function pointer; pass state through a `void*` context as above.
- Capturing a pointer or `std::string_view` by value copies the view, not the data.
- Comparators for `std::sort` must be a strict weak ordering: `<=` is undefined behavior.

## Related

- [[callback-patterns-in-c]]
- [[function-pointers]]
- [[type-erasure]]
- [[object-lifetime-cpp]]
- [[templates-basics]]
