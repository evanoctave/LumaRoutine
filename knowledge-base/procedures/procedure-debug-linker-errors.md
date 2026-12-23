---
id: kb-procedure-debug-linker-errors
title: "Procedure: debug linker errors"
type: procedure
domain: toolchain
tags: [procedure, linker, build]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [link error triage]
sources: [tb-3-07-linkers-loaders-and-object-files, tb-3-08-build-systems-make-and-cmake]
---

# Procedure: debug linker errors

## When to use
The build compiles every file but fails at link time. The linker joins object files and libraries and resolves each symbol to one definition.

## What you need
The full first error, the exact link command (`make V=1`, `make -n`, or `cmake --build . --verbose`), `nm`, a map file.

## Decision path
```mermaid
flowchart TD
  A["Link fails"] --> B{"Which message?"}
  B -->|undefined reference| C["Is it defined in any object?"]
  B -->|multiple definition| D["Find both definers"]
  B -->|region overflowed| E["Read the map file"]
  B -->|cannot find -l| F["Library name and search path"]
  C -->|no| G["Add source or library"]
  C -->|yes| H["Name mangling, static, order"]
```

## Steps
1. **Read the first error only** and note the symbol and the referencing object. The final `ld returned 1 exit status` line is only the summary.
2. **Undefined reference: search for a definition.** `nm -C *.o lib*.a | grep symbol`. `T` or `D` means defined; `U` means only used; a lowercase `t` means local to that file.
3. **Not defined anywhere:** the source file is not in the build, the function name differs, or it was compiled out by `#if`.
4. **Defined but unresolved:**
   - Appears as `_Z...` without `-C`: C++ mangling; wrap the C declaration in `extern "C"` ([[name-mangling-and-extern-c]]).
   - Local symbol: `static` hides it ([[static-keyword]]).
   - In a static library: put `-lfoo` after the objects that use it; the linker scans left to right.
   - C99 `inline` without an external definition ([[inline-functions-c]]).
   - C++ template defined only in a `.cpp`, or a missing first virtual function (undefined vtable).
5. **Multiple definition:** usually a variable defined in a header. Declare it `extern` in the header and define it once ([[extern-and-linkage]]). Trace every reference with `-Wl,-y,symbol`.
6. **Bare-metal syscalls** (`_sbrk`, `_write`, `_exit` undefined): provide them or link with `--specs=nosys.specs` as stubs ([[newlib-and-syscalls]]).
7. **Region `FLASH` or `RAM` overflowed:** link with `-Wl,-Map=app.map`, then check `arm-none-eabi-nm --size-sort --print-size app.elf` once it fits (temporarily enlarge the region to get an ELF). Look for float formatting, large `const` tables lacking `const`, unused sections (`-ffunction-sections -fdata-sections -Wl,--gc-sections`).
8. **Verify** with a clean rebuild; stale objects cause phantom errors.

## Healthy result
Link succeeds with no warnings, and `arm-none-eabi-size app.elf` fits the part with margin. After `--gc-sections`, check that the vector table survived (it needs `KEEP` in the linker script); a tiny image is a red flag.

## Common dead ends
- Adding `#include` lines: headers declare, they do not provide definitions.
- Using `--allow-multiple-definition`, which silently picks one.

## Pitfalls
- A weak default handler stays in use because your handler name is misspelled: no error at all.
- Mixing `-mfloat-abi` settings between objects and libraries.

## Related
[[compilation-pipeline]], [[object-files-and-elf]], [[linker-scripts]], [[map-files]], [[binutils-tools]], [[static-vs-dynamic-linking]], [[symbol-visibility]]
