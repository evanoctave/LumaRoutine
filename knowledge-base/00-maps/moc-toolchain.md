---
id: kb-moc-toolchain
title: "Map of content: toolchain"
type: moc
domain: toolchain
tags: [toolchain, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [toolchain map]
sources: [tb-3-07-linkers-loaders-and-object-files, tb-3-08-build-systems-make-and-cmake]
---

# Map of content: toolchain

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `toolchain/` directory.

## From source to image

- [[compilation-pipeline]]: open this when you cannot tell which build stage failed.
- [[object-files-and-elf]]: open this when you need to know what is inside a `.o` or `.elf`.
- [[sections-text-data-bss]]: open this when flash or RAM use is larger than expected.
- [[symbol-visibility]]: open this when a name clashes, is missing, or an override does not take effect.
- [[static-vs-dynamic-linking]]: open this when a library links but will not load, or link order bites.

## Bare metal

- [[arm-none-eabi-toolchain]]: open this when choosing Cortex-M compiler and linker flags.
- [[linker-scripts]]: open this when placing code or data at a chosen address.
- [[startup-code]]: open this when nothing reaches `main` or globals hold garbage.
- [[newlib-and-syscalls]]: open this when `printf` or `malloc` misbehaves on the target.
- [[semihosting]]: open this when you want output from QEMU or a probe without a serial driver.

## Compiler behaviour

- [[gcc-warning-flags]]: open this when starting a project or silencing a warning.
- [[optimization-levels]]: open this when behaviour changes between debug and release.
- [[link-time-optimization]]: open this when trying `-flto` or something broke after enabling it.
- [[compiler-attributes]]: open this when you need placement, alignment, weak or format checks.

## Building

- [[make-essentials]]: open this when writing or debugging a Makefile.
- [[cmake-essentials]]: open this when writing `CMakeLists.txt` or a build will not reconfigure.
- [[cross-compilation]]: open this when building for a machine other than the one you are on.

## Inspecting and debugging

- [[binutils-tools]]: open this when turning an address or symbol into an answer.
- [[map-files]]: open this when asking why something is in the image or where it went.
- [[sanitizers]]: open this when host code crashes, corrupts memory or races.
- [[gdb-essentials]]: open this when you need to stop a program and look.

## Suggested reading order

1. [[compilation-pipeline]], [[gcc-warning-flags]], [[make-essentials]]
2. [[gdb-essentials]], [[sanitizers]], [[optimization-levels]]
3. [[object-files-and-elf]], [[sections-text-data-bss]], [[static-vs-dynamic-linking]], [[symbol-visibility]]
4. [[cmake-essentials]], [[binutils-tools]]
5. [[cross-compilation]], [[arm-none-eabi-toolchain]], [[linker-scripts]], [[startup-code]]
6. [[newlib-and-syscalls]], [[semihosting]], [[map-files]], [[compiler-attributes]], [[link-time-optimization]]

## Textbook chapters

- `tb-1-01-c-foundations-and-build-process`
- `tb-3-06-compiler-internals`
- `tb-3-07-linkers-loaders-and-object-files`
- `tb-3-08-build-systems-make-and-cmake`
- `tb-3-09-debugging-tools-and-methodology`
- `tb-4-02-bare-metal-programming-and-startup`
- `tb-6-09-embedded-linux-and-cross-compilation`

## Reference sheets, procedures and snippets

- Sheets: [[sheet-gcc-flags]], [[sheet-gdb-commands]], [[sheet-make-syntax]], [[sheet-cmake-commands]]
- Procedures: [[procedure-debug-linker-errors]], [[procedure-debug-segfault]], [[procedure-debug-hardfault]]
- Snippets: [[snippet-makefile-skeleton]], [[snippet-cmake-skeleton]]
- Related terms: [[glossary-toolchain-and-debugging]]
