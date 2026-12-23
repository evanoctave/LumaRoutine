---
id: kb-std-optional-variant-expected
title: "std::optional, std::variant and std::expected"
type: note
domain: cpp
tags: [cpp, error-handling, vocabulary-types]
difficulty: 2
status: draft
prerequisites: [kb-exceptions-vs-error-codes]
next: []
verified: false
updated: 2026-12-23
aliases: [optional, variant, expected, sum types]
sources: [tb-2-06-error-handling-strategies]
---

# std::optional, std::variant and std::expected

Three value types that hold "one of several possibilities" inside the object itself, without heap allocation of their own.

| Type | Holds | Standard | Use for |
|---|---|---|---|
| `std::optional<T>` | a `T` or nothing | C++17 | absence is normal and needs no reason |
| `std::variant<A, B, ...>` | exactly one alternative | C++17 | closed set of kinds, state machines |
| `std::expected<T, E>` | a `T` or an error `E` | **C++23** | failure with a reason |

```cpp
#include <optional>
#include <variant>

std::optional<int> find(const int* a, int n, int key) {
    for (int i = 0; i < n; ++i)
        if (a[i] == key) return i;
    return std::nullopt;
}

struct Idle {};
struct Busy { int remaining; };
using State = std::variant<Idle, Busy>;

template <class... F> struct overloaded : F... { using F::operator()...; };
template <class... F> overloaded(F...) -> overloaded<F...>;

State tick(State s) {
    return std::visit(overloaded{
        [](Idle) -> State { return Idle{}; },
        [](Busy b) -> State {
            if (b.remaining > 1) return Busy{b.remaining - 1};
            return Idle{};
        },
    }, s);
}
```

`std::expected` needs `-std=c++23` and library support. GCC 13 compiles this; Clang 18 using the GCC 13 standard library rejects it, so check the `__cpp_lib_expected` macro:

```cpp23
#include <expected>

enum class Err { div_by_zero };

std::expected<int, Err> divide(int a, int b) {
    if (b == 0) return std::unexpected(Err::div_by_zero);
    return a / b;
}
int demo() { return divide(6, 0).value_or(-1); }
```

## Pitfalls

- `*opt` or `*exp` when empty is undefined behavior; `.value()` throws.
- `opt.value_or(f())` evaluates `f()` even when a value is present.
- `if (opt)` on `optional<bool>` tests presence, not the stored boolean.
- `std::visit` fails to compile if an alternative is unhandled; a generic `auto` fallback lambda removes that protection.
- A `variant` is at least as large as its largest alternative plus an index.

## Related

- [[exceptions-vs-error-codes]]
- [[enum-class]]
- [[state-machines]]
- [[unions-and-type-punning]]
- [[type-erasure]]
