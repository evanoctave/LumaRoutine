---
id: kb-compilation-pipeline
title: "Compilation pipeline"
type: note
domain: toolchain
tags: [toolchain, build, compiler, linker]
difficulty: 1
status: draft
prerequisites: []
next: [kb-object-files-and-elf]
verified: false
updated: 2026-12-23
aliases: ["build stages", "translation phases"]
sources: [tb-1-01-c-foundations-and-build-process, tb-3-06-compiler-internals]
---

# Compilation pipeline

The compilation pipeline is the chain that turns source text into a runnable image: preprocessor, compiler proper, assembler, linker. `gcc` and `g++` are drivers that run these stages for you; knowing which stage failed tells you where to look.

| Stage | Input to output | Stop here with | Typical errors |
|---|---|---|---|
| Preprocess | `.c` to `.i` | `-E` | missing header, macro expansion surprises |
| Compile | `.i` to `.s` (assembly) | `-S` | syntax and type errors, warnings |
| Assemble | `.s` to `.o` (object file) | `-c` | bad inline assembly, wrong `-mcpu` |
| Link | `.o` and `.a` to executable | (default) | undefined reference, multiple definition, region overflow |

Each `.c` file plus everything it includes is one **translation unit**, compiled with no knowledge of the others. Headers give the compiler declarations; the linker matches names to definitions afterwards.

```sh
gcc -std=c11 -E main.c -o main.i          # what the compiler really sees
gcc -std=c11 -O2 -S main.c -o main.s      # what it generated
gcc -std=c11 -O2 -c main.c -o main.o
gcc main.o util.o -o app
gcc -v main.c                             # show every sub-command run
gcc -H -c main.c                          # show the include tree
gcc -save-temps -c main.c                 # keep .i and .s
```

## Pitfalls

- A compiler error names a line; a linker error names a symbol. Do not hunt for a missing `#include` to fix an `undefined reference`: the definition's object file or library is missing from the link.
- With static libraries, order matters for GNU `ld`: put `-lfoo` after the objects that use it.
- Changing a header does not rebuild dependants unless the build system tracks it (`-MMD -MP` in Make).
- Passing `-D` or `-std` to only some translation units gives them different views of the same types.

## Related

- [[object-files-and-elf]]
- [[c-preprocessor-macros]]
- [[extern-and-linkage]]
- [[static-vs-dynamic-linking]]
- [[make-essentials]]
- [[procedure-debug-linker-errors]]
