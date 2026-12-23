---
id: kb-std-span-and-string-view
title: "std::span and std::string_view"
type: note
domain: cpp
tags: [cpp, views, buffers]
difficulty: 2
status: draft
prerequisites: [kb-object-lifetime-cpp]
next: []
verified: false
updated: 2026-12-23
aliases: [span, string_view, non-owning view]
sources: [tb-2-05-stl-containers-and-algorithms]
---

# std::span and std::string_view

`std::span<T>` (C++20) is a non-owning view of contiguous `T`s: a pointer plus a length. `std::string_view` (C++17) is the read-only equivalent for characters. They replace `(const T* p, size_t n)` parameter pairs and copy cheaply, so pass them by value.

| | Elements | Writable | Built from |
|---|---|---|---|
| `std::span<T>` | any `T` | yes, unless `T` is const | C array, `std::array`, `vector`, pointer + size |
| `std::span<T, N>` | fixed extent `N`; only a pointer need be stored | same | size known at compile time |
| `std::string_view` | `char` | no | literal, `std::string`, pointer + size |

```cpp
#include <cstdint>
#include <numeric>
#include <span>
#include <string_view>

std::uint8_t sum8(std::span<const std::uint8_t> d) {
    return static_cast<std::uint8_t>(std::accumulate(d.begin(), d.end(), 0u));
}

std::string_view key_of(std::string_view line) {
    return line.substr(0, line.find('='));   // no allocation
}

std::uint8_t demo() {
    std::uint8_t buf[8] = {1, 2, 3};
    return sum8(buf) + sum8(std::span(buf).first(3));
}
```

## Pitfalls

- **Dangling:** `std::string_view v = make_string();` views a temporary that dies at the semicolon. Returning a view of a local, or keeping one across a `vector` reallocation, is the same bug.
- `string_view::data()` is **not** guaranteed to be null-terminated. Do not pass it to `printf("%s")` or a C API; print with `"%.*s"` and an `int` length.
- `span::operator[]`, `first`, `last` and `subspan` with out-of-range arguments are undefined behavior. `string_view::substr` checks the start position and throws.
- `const std::span<T>` still allows writing elements; use `std::span<const T>`.
- `string_view{"a\0b"}` stops at the first zero; pass the length to keep it.

## Related

- [[object-lifetime-cpp]]
- [[c-string-handling]]
- [[array-to-pointer-decay]]
- [[const-and-constexpr]]
- [[ring-buffer]]
