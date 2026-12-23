---
id: kb-moc-cpp
title: "Map of content: C++"
type: moc
domain: cpp
tags: [moc, cpp]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [C++ map]
sources: [tb-2-01-cpp-core-language, tb-2-08-cpp-for-embedded-systems]
---

# Map of content: C++

Lookup index for modern C++ (C++20 unless a note says otherwise).

## Ownership and lifetime

- [[raii]]: open this when a resource leaks on an early return.
- [[rule-of-zero-three-five]]: open this when you write a destructor or a class copies wrongly.
- [[smart-pointers]]: open this when deciding who owns a heap object.
- [[object-lifetime-cpp]]: open this when a pointer or reference might dangle.
- [[std-span-and-string-view]]: open this when passing a buffer or text without copying.

## Values and moves

- [[value-categories]]: open this when a reference will not bind or an overload surprises you.
- [[move-semantics]]: open this when something copies that should move.

## Compile-time and generic code

- [[const-and-constexpr]]: open this when you want a table or check done at compile time.
- [[templates-basics]]: open this when writing generic code or hitting a template link error.
- [[concepts-cpp20]]: open this when constraining a template or reading a constraint error.
- [[lambda-expressions]]: open this when writing a callback or choosing captures.

## Types, polymorphism and errors

- [[enum-class]]: open this when modelling modes, states or flags.
- [[virtual-functions-and-vtables]]: open this when you need run-time dispatch or see a vtable link error.
- [[exceptions-vs-error-codes]]: open this when designing how a function reports failure.
- [[std-optional-variant-expected]]: open this when a result may be absent, one of several kinds, or an error.

## Linking and start-up

- [[one-definition-rule]]: open this on "multiple definition" or header-defined objects.
- [[name-mangling-and-extern-c]]: open this when mixing C and C++ or an interrupt handler never runs.
- [[static-initialization-order]]: open this when a global is empty or wrong before `main`.

## Firmware and concurrency

- [[cpp-in-embedded]]: open this when setting up C++ build flags for a microcontroller.
- [[cpp-atomics-and-memory-order]]: open this when threads or an interrupt share a flag or counter.

## Suggested reading order

1. [[raii]], [[object-lifetime-cpp]], [[smart-pointers]]
2. [[value-categories]], [[move-semantics]], [[rule-of-zero-three-five]]
3. [[enum-class]], [[const-and-constexpr]], [[std-span-and-string-view]]
4. [[lambda-expressions]], [[templates-basics]], [[concepts-cpp20]]
5. [[virtual-functions-and-vtables]], [[exceptions-vs-error-codes]], [[std-optional-variant-expected]]
6. [[one-definition-rule]], [[static-initialization-order]], [[name-mangling-and-extern-c]]
7. [[cpp-atomics-and-memory-order]], [[cpp-in-embedded]]

## Textbook chapters

`tb-2-01-cpp-core-language`, `tb-2-02-raii-and-resource-management`, `tb-2-03-move-semantics-and-value-categories`, `tb-2-04-templates-and-generic-programming`, `tb-2-05-stl-containers-and-algorithms`, `tb-2-06-error-handling-strategies`, `tb-2-07-concurrency-and-multithreading`, `tb-2-08-cpp-for-embedded-systems`.

## Related sheets, procedures and snippets

- Sheets: [[sheet-cpp-standard-library]], [[sheet-gcc-flags]], [[sheet-big-o-of-data-structures]]
- Glossary: [[glossary-c-and-cpp]]
- Procedures: [[procedure-debug-segfault]], [[procedure-debug-linker-errors]], [[procedure-find-memory-leak]], [[procedure-find-data-race]], [[procedure-code-review-checklist]]
- Snippets: [[snippet-scope-guard-cpp]]
- Patterns: [[pimpl-idiom]], [[crtp]], [[type-erasure]]

## Related

- [[HOME]]
- [[moc-c]]
- [[moc-embedded]]
