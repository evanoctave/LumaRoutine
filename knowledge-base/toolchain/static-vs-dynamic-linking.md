---
id: kb-static-vs-dynamic-linking
title: "Static vs dynamic linking"
type: note
domain: toolchain
tags: [toolchain, linker, libraries]
difficulty: 2
status: draft
prerequisites: [kb-compilation-pipeline]
next: [kb-symbol-visibility]
verified: false
updated: 2026-12-23
aliases: ["static libraries", "shared libraries", ".a and .so"]
sources: [tb-3-07-linkers-loaders-and-object-files]
---

# Static vs dynamic linking

Static linking copies the needed code from archives (`.a`) into the executable at build time. Dynamic linking records a dependency on a shared object (`.so`, or `.dylib` on macOS) that the dynamic loader maps in at run time. Bare-metal firmware is linked statically.

| | Static | Dynamic |
|---|---|---|
| Deployment | one file | program plus matching libraries |
| Library fix | relink every program | replace the library (keep the ABI) |
| Memory | each binary has its copy | code pages shared between processes |
| Startup | no symbol resolution | loader resolves symbols |

ABI means application binary interface: the sizes, layouts, names and calling rules that already-compiled code depends on.

```sh
gcc -c a.c b.c
ar rcs libfoo.a a.o b.o                  # static archive
gcc main.o -L. -lfoo -o app              # -l after the objects that need it

gcc -fPIC -shared a.c b.c -o libfoo.so   # shared object (-fPIC: position independent)
gcc main.o -L. -lfoo -Wl,-rpath,'$ORIGIN' -o app

ldd app            # which shared libraries resolve (Linux; not for untrusted files)
readelf -d app     # NEEDED, RUNPATH
```

`ld` takes an archive **member** only if it resolves a symbol that is undefined at that point in the command line.

## Pitfalls

- `gcc -lfoo main.o` can fail with undefined references although the library is correct: wrong order.
- Link succeeds but `error while loading shared libraries` at run time: `-L` affects only the build. Use an rpath, install the library, or set `LD_LIBRARY_PATH` for a test run.
- Changing a public struct's layout breaks old binaries without any link error.
- Fully static linking with glibc still loads plugins at run time for name lookup (`getaddrinfo`); the linker warns about it.
- Licence terms (for example the LGPL) can treat static and dynamic linking differently.

## Related

- [[compilation-pipeline]]
- [[symbol-visibility]]
- [[object-files-and-elf]]
- [[link-time-optimization]]
- [[virtual-memory]]
- [[procedure-debug-linker-errors]]
