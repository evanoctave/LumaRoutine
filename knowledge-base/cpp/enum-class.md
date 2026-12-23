---
id: kb-enum-class
title: "enum class (scoped enumerations)"
type: note
domain: cpp
tags: [cpp, enum, types]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [scoped enum]
sources: [tb-2-01-cpp-core-language]
---

# enum class (scoped enumerations)

An `enum class` is an enumeration whose names are scoped (`Color::red`) and which does not convert implicitly to or from integers. It may fix its underlying type, which fixes its size.

| | `enum` | `enum class` |
|---|---|---|
| Name scope | leaks into the enclosing scope | inside the enum |
| To integer | implicit | explicit cast |
| Default underlying type | implementation-chosen | `int` |

```cpp
#include <cstdint>
#include <type_traits>

enum class Mode : std::uint8_t { input = 0, output = 1, alternate = 2, analog = 3 };
static_assert(sizeof(Mode) == 1);

constexpr unsigned raw(Mode m) {
    return static_cast<std::underlying_type_t<Mode>>(m);   // C++23: std::to_underlying
}
static_assert(raw(Mode::analog) == 3u);

enum class Flags : std::uint8_t { none = 0, rx = 1, tx = 2 };
constexpr Flags operator|(Flags a, Flags b) {             // opt in to bit operations
    return static_cast<Flags>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}

int pins(Mode m) {
    switch (m) {                    // no default: -Wall warns on a missing case
        case Mode::input:     return 1;
        case Mode::output:    return 2;
        case Mode::alternate: return 3;
        case Mode::analog:    return 4;
    }
    return 0;                       // reachable: value may be outside the list
}
```

## Pitfalls

- With a fixed underlying type, any value of that type is a valid value of the enum, including ones with no enumerator. Validate bytes from the wire or a register before casting.
- A `default:` label silences the missing-enumerator warning.
- `printf("%d", m)` passes the enum type itself; cast to an integer first.
- C headers cannot include `enum class`; use a plain enum or integers across an `extern "C"` boundary.

## Related

- [[name-mangling-and-extern-c]]
- [[state-machines]]
- [[std-optional-variant-expected]]
- [[fixed-width-integers]]
- [[bit-manipulation-tricks]]
