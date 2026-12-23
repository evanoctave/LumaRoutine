---
id: kb-name-mangling-and-extern-c
title: 'Name mangling and extern "C"'
type: note
domain: cpp
tags: [cpp, linking, abi, interop]
difficulty: 2
status: draft
prerequisites: [kb-one-definition-rule]
next: [kb-cpp-in-embedded]
verified: false
updated: 2026-12-23
aliases: [extern C, name mangling, c++filt]
sources: [tb-2-01-cpp-core-language, tb-3-07-linkers-loaders-and-object-files]
---

# Name mangling and extern "C"

C++ compilers encode namespaces, classes and parameter types into each symbol name (**name mangling**) so that overloads get distinct linker symbols. C does not. `extern "C"` gives a function C language linkage: its symbol is unmangled, so C code, assembly and vector tables can refer to it.

Under the Itanium C++ ABI (used by GCC and Clang on Linux and for Arm embedded targets, the latter with Arm-specific variations):

| Declaration | Symbol |
|---|---|
| `int add(int, int)` | `_Z3addii` |
| `extern "C" int add(int, int)` | `add` |

Inspect with `nm file.o`; demangle with `nm -C` or `c++filt`.

A header usable from both languages:

```cpp
#ifdef __cplusplus
extern "C" {
#endif

int driver_init(void);
void driver_on_rx(unsigned char byte);

#ifdef __cplusplus
}
#endif
```

Interrupt handlers defined in C++ must use the exact name in the startup file's vector table:

```cpp
extern "C" void SysTick_Handler(void) {}
```

## Pitfalls

- A mangled interrupt handler still links. The startup file's weak default alias stays in the vector table, so the interrupt lands in the default handler (often an endless loop).
- `undefined reference to 'f(int)'` with a demangled signature, for a C function, means the C header lacked the guard.
- `extern "C"` functions cannot be overloaded, and it does not apply to member functions.
- It changes linkage only. The body is still C++, but types in the interface should be C-compatible, and exceptions must not propagate into C callers.
- `__cplusplus` is defined by C++ compilers only; a bare `extern "C"` block in a shared header breaks the C build.

## Related

- [[one-definition-rule]]
- [[extern-and-linkage]]
- [[symbol-visibility]]
- [[binutils-tools]]
- [[startup-code]]
- [[cpp-in-embedded]]
- [[procedure-debug-linker-errors]]
