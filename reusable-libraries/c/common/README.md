---
id: lib-c-common
title: eos_common - status codes and helper macros
type: doc
domain: c
tags: [library, status-codes, x-macro]
verified: "make test, make SAN=1 test and make CC=clang test passed on Linux x86-64 (gcc 13.3, clang 18.1) on 2026-12-23; not run on hardware"
updated: 2026-12-23
---

# eos_common - status codes and helper macros

**What it is.** The shared vocabulary of the eos libraries: one status-code enum
(`eos_status_t`) with string conversion, and a handful of portable helper macros
(`EOS_ARRAY_LEN`, `EOS_CONTAINER_OF`, `EOS_ALIGN_UP`, ...). **What it is not:** an error-context
or logging facility (see `../log/` and `../error/`).

## Quick start

```c
#include "eos/status.h"

eos_status_t st = do_something();
if (st != EOS_OK) {
    printf("failed: %s (%s)\n", eos_status_str(st), eos_status_name(st));
}
```

## API summary

| Symbol | Purpose | Cost | ISR-safe |
|---|---|---|---|
| `eos_status_t` | status enum; `EOS_OK` = 0, all errors negative | - | - |
| `eos_status_str(st)` | human-readable text, never NULL | O(1) switch | yes |
| `eos_status_name(st)` | symbolic name such as `"EOS_ERR_FULL"` | O(1) switch | yes |
| `eos/compiler.h` macros | array length, min/max, power-of-two test, align up, container-of, static assert, attributes | compile time | yes |

## Design rationale

* **One enum for all libraries** so that errors compose across layers without translation tables.
* **Negative error values** leave non-negative return values free for lengths and counts.
* **X-macro table** (`EOS_STATUS_TABLE`) keeps the enum, the names and the texts in one place; the
  `switch` without a `default:` makes a forgotten entry a compiler warning.

## Memory and performance

No RAM. The two functions and their string literals are a few hundred bytes of read-only data;
measure with `size build/libeos_common.a` for your toolchain (not cross-compiled here).

## Concurrency and interrupt safety

Pure functions returning pointers to string literals: safe from any context.

## Limitations

The code set is deliberately small. Add a code only when a caller needs to *act* differently on it.

## Verification

`make test`, `make SAN=1 test`, `make CC=clang test` - all passed on Linux x86-64 (2026-12-23).
Not run on hardware.

## Related

Textbook: `tb-1-08-preprocessor-linkage-and-qualifiers` (X-macros), `tb-1-12-defensive-c-and-coding-standards`.

## Licence

MIT - see the repository `LICENSE`.
