---
id: kb-const-and-constexpr
title: "const, constexpr, consteval and constinit"
type: note
domain: cpp
tags: [cpp, const, compile-time]
difficulty: 2
status: draft
prerequisites: []
next: [kb-templates-basics]
verified: false
updated: 2026-12-23
aliases: [constexpr, consteval, constinit]
sources: [tb-2-01-cpp-core-language, tb-2-08-cpp-for-embedded-systems]
---

# const, constexpr, consteval and constinit

`const` means "not modifiable through this name"; its value may be known only at run time. `constexpr` on a variable means its value is computed at compile time and it is const. `constexpr` on a function means it **may** be evaluated at compile time. `consteval` means every call **must** be. `constinit` means a static or thread-local variable is initialized without run-time code, yet stays mutable.

| Keyword | On | Compile-time guaranteed | Mutable afterwards |
|---|---|---|---|
| `const` | variable | no | no |
| `constexpr` | variable | yes | no |
| `constexpr` | function | only where a constant is required | n/a |
| `consteval` | function (C++20) | yes | n/a |
| `constinit` | static variable (C++20) | initialization only | yes |

```cpp
#include <array>
#include <cstdint>

consteval std::uint32_t bit(unsigned n) { return std::uint32_t{1} << n; }

constexpr std::array<std::uint16_t, 8> make_squares() {
    std::array<std::uint16_t, 8> t{};
    for (unsigned i = 0; i < t.size(); ++i)
        t[i] = static_cast<std::uint16_t>(i * i);
    return t;
}
constexpr auto squares = make_squares();   // no run-time setup
static_assert(squares[7] == 49);
static_assert(bit(5) == 0x20u);

constinit std::uint32_t tick_count = 0;    // mutable, no static-init-order risk
```

Member functions marked `const` can be called on const objects and should not change observable state.

## Pitfalls

- Assuming a `constexpr` function always runs at compile time. Force it by initializing a `constexpr` variable.
- `const char* p` (pointee const) versus `char* const p` (pointer const).
- `constexpr` pointer: `constexpr char* p` makes the pointer const, not the characters.
- A namespace-scope `const` variable has internal linkage unless declared `extern` or `inline`.
- Using `const_cast` to write to an object that was defined const: undefined behavior.
- On a microcontroller, constant data normally lands in flash (`.rodata`); confirm in the map file rather than assuming.

## Related

- [[const-correctness]]
- [[static-initialization-order]]
- [[templates-basics]]
- [[one-definition-rule]]
- [[sections-text-data-bss]]
- [[map-files]]
