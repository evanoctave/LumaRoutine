---
id: lib-standard
title: Library standard for reusable-libraries
type: doc
domain: meta
tags: [libraries, standard, cmake, api-design]
updated: 2026-12-23
---

# Library standard

Every library under `reusable-libraries/c/<lib>/` and `reusable-libraries/cpp/<lib>/` follows this
standard so that any of them can be copied into a project, read in one sitting, and trusted.
`c/common/` is the smallest complete example of the layout.

## Layout

```
c/<lib>/
  README.md               front matter (type: doc) + the sections listed below
  include/eos/<lib>.h     public API, Doxygen comments on every public symbol
  src/<lib>.c             implementation (more files if needed; private headers stay in src/)
  tests/test_<lib>.c      unit tests using c/test-framework/utest.h
  examples/<name>.c       at least one small, runnable example of realistic use
  CMakeLists.txt          uses cmake/EngosCommon.cmake (eos_configure, eos_add_test, eos_require)
  Makefile                one line: include ../../cmake/lib.mk   (make, make test, make SAN=1 test)
```

C++ libraries live in `cpp/<lib>/` with `include/eos/<lib>.hpp`, namespace `eos`, C++20, header-only
where practical (CMake `INTERFACE` target), tests as plain executables returning non-zero on failure.

## Naming

* Public symbols: `eos_<lib>_<verb>` functions, `eos_<lib>_t` types, `EOS_<LIB>_...` macros.
* CMake target: `eos_<lib>` (dashes in directory names become underscores).
* Include as `#include "eos/<lib>.h"`.
* Status codes come from `eos/status.h` (`eos_status_t`, `EOS_OK == 0`, errors negative). Do not
  invent per-library error enums unless the library has domain-specific outcomes; if it does, map
  them onto `eos_status_t` at the API boundary and document the mapping.

## API rules

1. **No hidden state.** Every object is a caller-owned struct initialized by `eos_<lib>_init()`.
   No globals, no singletons (a logging default sink is the single allowed exception, documented).
2. **No dynamic allocation** in libraries intended for firmware. The caller supplies storage
   (buffer pointer + size). A library that allocates says so in the first paragraph of its README.
3. **Validate arguments** at the public boundary: NULL pointers and bad sizes return `EOS_ERR_ARG`;
   they never crash. Internal invariants use `assert`.
4. **Buffers travel with lengths.** `(ptr, len)` pairs, `size_t` for sizes, `const` on inputs.
5. **Document, per function:** complexity, whether it may block, whether it is safe to call from an
   interrupt handler, and which calls may run concurrently (for example "one producer context and
   one consumer context").
6. **Freestanding where possible.** State in the README whether the library needs a hosted libc,
   POSIX, or nothing beyond `<stdint.h>/<stddef.h>/<stdbool.h>/<string.h>`.
7. **Portability.** C11, no compiler extensions in public headers, no assumptions about endianness
   or `int` width. Host builds on Linux and macOS (gcc and clang), x86-64 and arm64. POSIX-only
   libraries say so and guard their CMake target.
8. **C++ friendly.** Public C headers wrap declarations in `extern "C"` guards.

## Tests

* Cover: normal operation, every error return, boundaries (empty, full, size 0, size 1, wraparound),
  and at least one randomized test with a fixed seed checked against a trivially correct model
  where a model exists.
* Must pass under `make test`, `make SAN=1 test` (ASan + UBSan) and `make CC=clang test`.
  Concurrent code must also pass `make TSAN=1 test` where ThreadSanitizer works on the host.
* No timing-dependent assertions. No network access beyond loopback with ephemeral ports.

## README sections (in this order)

`# eos_<lib> - <one-line purpose>` · **What it is / is not** · **Quick start** (10-20 lines of code) ·
**API summary** (table: function, purpose, complexity, ISR-safe?) · **Design rationale** (the
decisions and the alternatives rejected) · **Memory and performance** (RAM per instance, code size
measured with `size` on the host object file and, where built, `arm-none-eabi-size` for Cortex-M4;
state how it was measured) · **Concurrency and interrupt safety** · **Limitations** ·
**Verification** (exact commands run and their result; "not run on hardware") · **Related**
(textbook chapters by id, other libraries) · **Licence** (MIT, see repository `LICENSE`).

## Honesty rules

* "Verified" means the listed commands were run and passed on the stated host. Nothing in this
  directory has run on a physical microcontroller unless a README says so with a date.
* Code-size numbers are measurements, never estimates. If a cross build was not done, say so.
* These libraries are teaching-grade and reusable, but they are not certified for safety-critical
  use.
