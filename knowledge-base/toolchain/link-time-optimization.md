---
id: kb-link-time-optimization
title: "Link-time optimization"
type: note
domain: toolchain
tags: [toolchain, lto, optimization, linker]
difficulty: 3
status: draft
prerequisites: [kb-optimization-levels]
next: [kb-map-files]
verified: false
updated: 2026-12-23
aliases: ["LTO", "-flto", "whole-program optimization"]
sources: [tb-3-06-compiler-internals, tb-4-24-firmware-optimization]
---

# Link-time optimization

Link-time optimisation (LTO) defers code generation until the link, so the compiler sees all translation units at once. It can inline across files, propagate constants and drop unused code, often shrinking firmware. With `-flto`, object files carry the compiler's intermediate representation.

```sh
gcc -O2 -flto -c a.c
gcc -O2 -flto -c b.c
gcc -O2 -flto a.o b.o -o app          # -flto and -O on the link line too
gcc-ar rcs libx.a a.o b.o             # archives of LTO objects: use the gcc wrappers
```

In CMake set the target property `INTERPROCEDURAL_OPTIMIZATION` to `ON`.

| Gain | Cost |
|---|---|
| cross-file inlining and dead-code removal | slower links, more memory |
| some type mismatches across files reported (`-Wlto-type-mismatch`) | harder debugging and map reading |

Why it exposes bugs: an opaque function call across files used to act as an accidental compiler barrier. After inlining, a missing `volatile` or barrier, or a strict-aliasing violation, can change behaviour.

Symbols referenced only from assembly or only by the hardware may be dropped. Mark them:

```c
#include <stdint.h>

__attribute__((used))
void fault_report(const uint32_t *frame)   /* called only from assembly */
{
    (void)frame;
}
```

## Pitfalls

- Interrupt handlers or the vector table disappearing: keep `KEEP()` in the linker script, mark with `used`, and check with `nm` that your handlers are present rather than the weak defaults.
- Weak and strong overrides involving static libraries can resolve differently; verify after enabling.
- Mixing compiler versions between objects: the intermediate format is not stable.
- Timing-dependent code and stack depth change with inlining; measure again.
- Enabling LTO just before a release. Turn it on early and test with it.

## Related

- [[optimization-levels]]
- [[map-files]]
- [[compiler-attributes]]
- [[symbol-visibility]]
- [[atomic-operations-and-barriers]]
- [[strict-aliasing]]
