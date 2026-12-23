---
id: kb-move-semantics
title: "Move semantics"
type: note
domain: cpp
tags: [cpp, move, performance]
difficulty: 3
status: draft
prerequisites: [kb-raii, kb-value-categories]
next: [kb-smart-pointers]
verified: false
updated: 2026-12-23
aliases: [std::move, move constructor, perfect forwarding]
sources: [tb-2-03-move-semantics-and-value-categories]
---

# Move semantics

A move transfers the guts of an object (for example a heap pointer) to another object instead of duplicating them, leaving the source valid for destruction or reassignment. A move constructor or move assignment takes an rvalue reference `T&&`. `std::move(x)` moves nothing: it is a cast to an rvalue that lets overload resolution pick the move operation, if one exists.

```cpp
#include <string>
#include <utility>
#include <vector>

struct Log {
    std::vector<std::string> lines;
    void add(std::string s) {                 // sink: take by value,
        lines.push_back(std::move(s));        // then move into place
    }
};

std::string make() {
    std::string s(100, 'x');
    return s;          // elided, or moved; do not write std::move(s)
}

template <class T>
void add_forwarded(Log& log, T&& s) {         // T&& deduced: forwarding reference
    log.add(std::forward<T>(s));              // copy lvalues, move rvalues
}

void demo(Log& log) {
    std::string name = "boot";
    log.add(name);              // copy; name unchanged
    log.add(std::move(name));   // move; name is valid but unspecified
    name = "reuse";             // assigning a new value is fine
    add_forwarded(log, make());
}
```

Moved-from standard library objects are "valid but unspecified" unless the type promises more: a moved-from `std::unique_ptr` is null.

## Pitfalls

- `std::move` on a `const` object yields `const T&&`, which binds to the copy constructor. The copy is silent.
- Reading a moved-from value and assuming it is empty.
- `return std::move(local);` prevents copy elision (named return value optimization).
- Inside a function taking `T&& x`, the expression `x` is an lvalue. Write `std::move(x)` to pass it on as an rvalue.
- Using `std::forward` outside a forwarding reference, or `std::move` on a forwarding reference (it steals from the caller's lvalue).
- Moving a `std::array` or a plain struct of scalars costs the same as copying: there is nothing to steal.

## Related

- [[value-categories]]
- [[rule-of-zero-three-five]]
- [[smart-pointers]]
- [[templates-basics]]
- [[object-lifetime-cpp]]
