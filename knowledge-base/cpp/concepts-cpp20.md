---
id: kb-concepts-cpp20
title: "Concepts (C++20)"
type: note
domain: cpp
tags: [cpp, templates, concepts, cpp20]
difficulty: 3
status: draft
prerequisites: [kb-templates-basics]
next: []
verified: false
updated: 2026-12-23
aliases: [requires clause, constraints]
sources: [tb-2-04-templates-and-generic-programming]
---

# Concepts (C++20)

A concept is a named compile-time predicate on template arguments. Constraining a template with it states the requirements in the signature, produces errors at the call site instead of deep in the body, and takes part in overload resolution: among viable candidates the more constrained one wins.

```cpp
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>

template <class T>
concept ByteSink = requires(T& s, std::span<const std::uint8_t> d) {
    { s.write(d) } -> std::same_as<std::size_t>;
};

template <std::unsigned_integral T>          // shorthand form
constexpr bool is_power_of_two(T v) { return v != 0 && (v & (v - 1)) == 0; }

std::size_t send(ByteSink auto& sink, std::span<const std::uint8_t> d) {
    return sink.write(d);
}

template <class T>
    requires std::integral<T> && (sizeof(T) <= 4)   // requires-clause
constexpr std::uint32_t widen(T v) { return static_cast<std::uint32_t>(v); }

struct Counter {
    std::size_t n = 0;
    std::size_t write(std::span<const std::uint8_t> d) { n += d.size(); return d.size(); }
};
static_assert(ByteSink<Counter>);
static_assert(!ByteSink<int>);
static_assert(is_power_of_two(64u));
```

Useful standard concepts in `<concepts>`: `same_as`, `convertible_to`, `derived_from`, `integral`, `unsigned_integral`, `floating_point`, `invocable`.

A concept-constrained interface gives static polymorphism: a driver can accept any bus type with the right members, including a fake one in host tests, with no virtual calls.

## Pitfalls

- A concept checks syntax, not meaning. `ByteSink` cannot verify that `write` really sends.
- `requires { sizeof(T) <= 4; }` only checks that the expression is valid; it is true for any complete type. Use a nested `requires sizeof(T) <= 4;` or a requires-clause.
- `requires requires` is legal but usually means a concept deserves a name.
- `std::integral` includes `bool` and the character types.

## Related

- [[templates-basics]]
- [[virtual-functions-and-vtables]]
- [[crtp]]
- [[std-span-and-string-view]]
- [[dependency-injection-in-c]]
