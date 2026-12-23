---
id: kb-value-categories
title: "Value categories: lvalue, prvalue, xvalue"
type: note
domain: cpp
tags: [cpp, value-categories, references]
difficulty: 3
status: draft
prerequisites: []
next: [kb-move-semantics]
verified: false
updated: 2026-12-23
aliases: [lvalue, rvalue, prvalue, xvalue, glvalue]
sources: [tb-2-03-move-semantics-and-value-categories]
---

# Value categories: lvalue, prvalue, xvalue

Every C++ **expression** has a type and a value category, which decides what references can bind to it and whether it may be moved from. An **lvalue** names an object you can refer to again. A **prvalue** ("pure rvalue") computes a value or initializes an object. An **xvalue** ("expiring value") names an object whose resources may be reused. `glvalue` = lvalue or xvalue (has identity); `rvalue` = prvalue or xvalue (movable).

| Expression | Category |
|---|---|
| `x`, `*p`, `a[i]` (array lvalue), `++i`, `"text"` | lvalue |
| call returning `T&` | lvalue |
| `42`, `a + b`, `i++`, `&x`, call returning `T` | prvalue |
| `std::move(x)`, call returning `T&&` | xvalue |

| Parameter | lvalue | const lvalue | rvalue |
|---|---|---|---|
| `T&` | yes | no | no |
| `const T&` | yes | yes | yes |
| `T&&` (not deduced) | no | no | yes |
| `T&&` with `T` deduced | yes | yes | yes |

```cpp
#include <type_traits>
#include <utility>

extern int x;
int by_value();
// decltype((expr)) encodes the category: T& lvalue, T&& xvalue, T prvalue.
static_assert(std::is_same_v<decltype((x)), int&>);
static_assert(std::is_same_v<decltype((std::move(x))), int&&>);
static_assert(std::is_same_v<decltype((by_value())), int>);
```

Since C++17 a prvalue is not turned into a temporary object until one is needed, so `T t = make();` with `make` returning `T` by value performs no copy or move, even if both are deleted.

## Pitfalls

- "Rvalue reference variables are rvalues." They are not: a named variable of type `T&&` is an lvalue expression.
- Confusing type with category. `T&&` is a type; xvalue is a property of an expression.
- `decltype(x)` gives the declared type of `x`; `decltype((x))` (extra parentheses) gives the category-based type.
- Returning `T&&` to a local: it dangles exactly like returning `T&`.

## Related

- [[move-semantics]]
- [[object-lifetime-cpp]]
- [[templates-basics]]
- [[const-and-constexpr]]
