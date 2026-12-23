---
id: kb-exceptions-vs-error-codes
title: "Exceptions versus error codes"
type: note
domain: cpp
tags: [cpp, error-handling, exceptions]
difficulty: 2
status: draft
prerequisites: [kb-raii]
next: [kb-std-optional-variant-expected]
verified: false
updated: 2026-12-23
aliases: [exceptions, noexcept, fno-exceptions, nodiscard]
sources: [tb-2-06-error-handling-strategies, tb-2-08-cpp-for-embedded-systems]
---

# Exceptions versus error codes

An exception transfers control up the stack to a matching `catch`, destroying automatic objects on the way. An error code is an ordinary return value the caller must inspect. Choose by who can handle the failure and what the target can afford.

| | Exceptions | Error codes / `expected` |
|---|---|---|
| Can be ignored | no (unhandled terminates) | yes, unless marked `nodiscard` |
| Visible at the call site | no | yes |
| Success-path cost | usually near zero | a test and branch |
| Failure-path cost | high, hard to bound | same as success |
| Code and table size | unwind tables and runtime support | small |
| Works in constructors | yes | needs a factory function |

```cpp
#include <charconv>
#include <string_view>
#include <system_error>

enum class [[nodiscard]] ParseError { ok, not_a_number, out_of_range };

ParseError parse_int(std::string_view s, int& out) noexcept {
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    if (ec == std::errc::result_out_of_range) return ParseError::out_of_range;
    if (ec != std::errc{} || ptr != s.data() + s.size()) return ParseError::not_a_number;
    return ParseError::ok;
}
```

Rules of thumb: bugs (broken invariants) get `assert` or a trap, not an error value; expected failures (timeout, bad input) get a return value; exceptions suit host software where failures are rare and handled far away. Firmware commonly builds with `-fno-exceptions`.

## Pitfalls

- A `noexcept` function that lets an exception escape calls `std::terminate`.
- Catching by value slices; catch `const std::exception&`.
- Code that is not exception safe: raw `new` or manual unlock between two calls that may throw. Use [[raii]].
- With `-fno-exceptions`, code containing `throw` or `try` does not compile under GCC, and library failures that would throw typically abort.
- Exceptions must not cross an `extern "C"` boundary or an interrupt handler.

## Related

- [[std-optional-variant-expected]]
- [[raii]]
- [[errno-and-error-returns]]
- [[error-handling-patterns]]
- [[error-handling-in-firmware]]
- [[cpp-in-embedded]]
