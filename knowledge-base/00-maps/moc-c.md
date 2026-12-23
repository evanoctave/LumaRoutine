---
id: kb-moc-c
title: "Map of content: C language"
type: moc
domain: c
tags: [c, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [C map]
sources: [tb-1-01-c-foundations-and-build-process]
---

# Map of content: C language

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `c/` directory.

## Integers and arithmetic

- [[fixed-width-integers]]: open this when a size is part of the contract or a `printf` format warns.
- [[integer-promotion]]: open this when 8-bit or 16-bit math gives a surprising result.
- [[usual-arithmetic-conversions]]: open this when a mixed-type comparison or product is wrong.
- [[signed-vs-unsigned-arithmetic]]: open this when choosing signedness or handling counter wrap.
- [[integer-overflow-in-c]]: open this when a size or time calculation could exceed its type.
- [[bitwise-operations]]: open this when setting, clearing or extracting register bits.

## Language rules and portability

- [[undefined-behavior]]: open this when code breaks only with optimisation on.
- [[implementation-defined-behavior]]: open this when porting code between compilers or targets.
- [[sequence-points]]: open this when one expression has two side effects.
- [[c-standard-versions]]: open this when picking `-std=` or a feature is rejected.

## Object layout and representation

- [[struct-padding-and-alignment]]: open this when `sizeof` a struct is larger than expected.
- [[bit-fields]]: open this when tempted to map a register or header onto a struct.
- [[unions-and-type-punning]]: open this when you need the raw bits of a value or a tagged variant.
- [[strict-aliasing]]: open this when casting a byte buffer to another pointer type.
- [[endianness]]: open this when bytes cross a wire, file or bus.

## Pointers and arrays

- [[pointer-arithmetic]]: open this when computing addresses or element distances.
- [[array-to-pointer-decay]]: open this when `sizeof` an array parameter is wrong.
- [[function-pointers]]: open this when building callbacks or dispatch tables.
- [[void-pointers]]: open this when writing type-agnostic interfaces.
- [[const-correctness]]: open this when deciding where `const` goes.
- [[restrict-keyword]]: open this when you see or want `restrict` on parameters.

## Storage, linkage and qualifiers

- [[storage-duration]]: open this when asking how long an object lives.
- [[static-keyword]]: open this when `static` could mean lifetime or visibility.
- [[extern-and-linkage]]: open this when the linker reports duplicate or missing symbols.
- [[volatile-keyword]]: open this when hardware or an interrupt changes a variable.

## Memory and strings

- [[malloc-free-rules]]: open this when allocating or releasing heap memory.
- [[memcpy-vs-memmove]]: open this when copying bytes, especially overlapping ones.
- [[c-string-handling]]: open this when building or parsing NUL-terminated strings.
- [[flexible-array-members]]: open this when a header is followed by a variable-length payload.

## Preprocessor, idioms and errors

- [[c-preprocessor-macros]]: open this when a macro expands to something unexpected.
- [[inline-functions-c]]: open this when `inline` causes a link error or replaces a macro.
- [[designated-initializers]]: open this when initialising structs or lookup tables by name or index.
- [[errno-and-error-returns]]: open this when designing or checking error results.

## Suggested reading order

1. Integers: [[fixed-width-integers]], [[integer-promotion]], [[usual-arithmetic-conversions]], [[signed-vs-unsigned-arithmetic]], [[integer-overflow-in-c]], [[bitwise-operations]].
2. Pointers: [[pointer-arithmetic]], [[array-to-pointer-decay]], [[const-correctness]], [[void-pointers]], [[function-pointers]].
3. Lifetime and linkage: [[storage-duration]], [[static-keyword]], [[extern-and-linkage]], [[malloc-free-rules]], [[c-string-handling]], [[memcpy-vs-memmove]], [[errno-and-error-returns]].
4. Layout: [[struct-padding-and-alignment]], [[endianness]], [[bit-fields]], [[flexible-array-members]], [[designated-initializers]].
5. Rules the optimiser relies on: [[undefined-behavior]], [[implementation-defined-behavior]], [[sequence-points]], [[strict-aliasing]], [[unions-and-type-punning]], [[restrict-keyword]], [[volatile-keyword]].
6. Build-level topics: [[c-preprocessor-macros]], [[inline-functions-c]], [[c-standard-versions]].

## Textbook chapters

`tb-1-01-c-foundations-and-build-process`, `tb-1-02-pointers-arrays-strings`, `tb-1-03-memory-model-stack-heap-static`, `tb-1-04-dynamic-memory-management`, `tb-1-05-structs-unions-layout-endianness`, `tb-1-06-bit-manipulation`, `tb-1-07-undefined-behavior-and-integer-rules`, `tb-1-08-preprocessor-linkage-and-qualifiers`, `tb-1-09-function-pointers-callbacks-state-machines`, `tb-1-12-defensive-c-and-coding-standards`.

## Reference sheets

- [[sheet-c-operator-precedence]]
- [[sheet-c-integer-types-and-limits]]
- [[sheet-printf-format-specifiers]]
- [[sheet-gcc-flags]]
- [[sheet-gdb-commands]]

## Procedures

- [[procedure-debug-segfault]]
- [[procedure-debug-hardfault]]
- [[procedure-find-memory-leak]]
- [[procedure-debug-stack-overflow]]
- [[procedure-debug-linker-errors]]
- [[procedure-code-review-checklist]]

## Snippets

- [[snippet-bit-set-clear-toggle]]
- [[snippet-bit-field-extract-insert]]
- [[snippet-read-le-be-integers]]
- [[snippet-endianness-swap]]
- [[snippet-static-assert]]
- [[snippet-saturating-add]]
- [[snippet-container-of]]
- [[snippet-array-length-macro]]
- [[snippet-safe-string-copy]]
