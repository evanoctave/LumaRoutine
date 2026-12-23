---
id: kb-templates-basics
title: "Templates basics"
type: note
domain: cpp
tags: [cpp, templates, generic]
difficulty: 3
status: draft
prerequisites: []
next: [kb-concepts-cpp20]
verified: false
updated: 2026-12-23
aliases: [function template, class template, instantiation, specialization]
sources: [tb-2-04-templates-and-generic-programming]
---

# Templates basics

A template is a pattern from which the compiler generates functions, classes or variables for specific arguments. Generation is called **instantiation** and happens at compile time, so there is no run-time dispatch cost. Parameters can be types or values (non-type template parameters).

```cpp
#include <array>
#include <cstddef>

template <class T>
constexpr T clamp_to(T v, T lo, T hi) { return v < lo ? lo : (hi < v ? hi : v); }

template <class T, std::size_t N>            // N is a compile-time value
class Stack {
    static_assert(N > 0, "capacity must be positive");
public:
    bool push(const T& v) {
        if (n_ == N) return false;
        data_[n_++] = v;
        return true;
    }
    std::size_t size() const { return n_; }
private:
    std::array<T, N> data_{};                // no heap
    std::size_t n_ = 0;
};

template <class T> struct Name    { static constexpr const char* v = "other"; };
template <>        struct Name<int> { static constexpr const char* v = "int"; };  // full specialization

static_assert(clamp_to(12, 0, 10) == 10);
```

Class templates can be partially specialized; function templates cannot (overload them instead). `if constexpr` discards the untaken branch inside a template, which replaces many specializations.

## Pitfalls

- Putting template definitions in a `.cpp` file. Users need the definition to instantiate it, giving "undefined reference". Put it in the header, or explicitly instantiate the needed types in the `.cpp`.
- `clamp_to(1, 0, 2.5)` fails: `T` cannot be both `int` and `double`.
- A dependent type needs `typename` (`typename C::value_type`); a dependent member template needs `.template`.
- In a class template derived from `Base<T>`, inherited members need `this->name`.
- Code size: each distinct argument set can emit another copy. Check with `nm --size-sort` or the map file.

## Related

- [[concepts-cpp20]]
- [[crtp]]
- [[type-erasure]]
- [[lambda-expressions]]
- [[one-definition-rule]]
- [[binutils-tools]]
