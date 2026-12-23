---
id: kb-symbol-visibility
title: "Symbol visibility"
type: note
domain: toolchain
tags: [toolchain, linker, symbols, libraries]
difficulty: 3
status: draft
prerequisites: [kb-object-files-and-elf]
next: [kb-static-vs-dynamic-linking]
verified: false
updated: 2026-12-23
aliases: ["visibility hidden", "exported symbols", "weak symbols"]
sources: [tb-3-07-linkers-loaders-and-object-files, tb-1-08-preprocessor-linkage-and-qualifiers]
---

# Symbol visibility

Symbol visibility controls who can refer to a name: only its own file, any object in the same linked module, or code outside a shared library. Keeping the exported set small prevents name clashes, speeds dynamic loading and lets the optimiser inline or delete more.

| Mechanism | Effect | `nm` letter for a function |
|---|---|---|
| `static` at file scope | internal linkage: this translation unit only | `t` |
| plain definition | external linkage, exported by a shared object by default on ELF | `T` |
| `visibility("hidden")` | usable across objects, not exported from the `.so` | `t` after linking |
| `__attribute__((weak))` | replaced by a strong definition if one exists | `W` |
| undefined | must be supplied by another object | `U` |

```c
/* build: gcc -shared -fPIC -fvisibility=hidden lib.c -o libdemo.so */
#define API __attribute__((visibility("default")))

static int counter;                 /* file only */
int lib_step(void) { return 2; }    /* hidden by -fvisibility=hidden */

API int lib_next(void)              /* exported */
{
    counter += lib_step();
    return counter;
}

API __attribute__((weak)) void lib_on_error(void) { } /* caller may override */
```

Check the result with `nm -D --defined-only libdemo.so`.

Weak definitions are how vendor startup files let you write `USART2_IRQHandler` in your own file and have it replace a default handler.

## Pitfalls

- A misspelled interrupt handler name does not override the weak default. It compiles cleanly and the interrupt lands in the default loop.
- A weak override inside a static library may never be pulled in if nothing else references that archive member.
- `-fvisibility=hidden` without marking the public API gives `undefined reference` in users of the library.
- Two non-`static` globals with the same name in different files are a multiple-definition error with GCC 10 and later (`-fno-common` default).

## Related

- [[static-keyword]]
- [[extern-and-linkage]]
- [[compiler-attributes]]
- [[binutils-tools]]
- [[one-definition-rule]]
- [[static-vs-dynamic-linking]]
