---
id: kb-valgrind-memcheck
title: "Valgrind Memcheck"
type: note
domain: debugging
tags: [debugging, valgrind, memory, leaks]
difficulty: 2
status: draft
prerequisites: [kb-reading-a-stack-trace]
next: []
verified: false
updated: 2026-12-23
aliases: [Valgrind, Memcheck]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# Valgrind Memcheck

Memcheck is the default tool of Valgrind, a framework that runs your unmodified binary on a synthetic processor and checks every memory access. It finds invalid reads and writes, use of uninitialized values, bad `free` calls and leaks, without recompiling. It is slow (commonly tens of times slower) and needs a supported platform: use it on Linux.

```bash
gcc -std=c11 -g -O0 v.c -o v
valgrind --leak-check=full --track-origins=yes --error-exitcode=1 ./v
```

`-g` gives line numbers. `--error-exitcode=1` makes scripts notice errors; by default Valgrind returns the program's own exit status.

## Messages

| Message | Meaning |
|---|---|
| `Invalid read/write of size N` | Out of bounds or after free; the next lines say "inside" or "after" which block |
| `Conditional jump or move depends on uninitialised value(s)` | A branch used garbage; `--track-origins=yes` shows where it was born |
| `Invalid free() / delete` | Double free or pointer not from `malloc` |
| `Mismatched free() / delete` | `new[]` paired with `free`, and similar |
| `Source and destination overlap` | Use `memmove` ([[memcpy-vs-memmove]]) |

## Leak summary

| Category | Meaning | Act? |
|---|---|---|
| definitely lost | No pointer to the block remains | Yes |
| indirectly lost | Reachable only through a lost block | Fix the root |
| possibly lost | Only an interior pointer remains | Inspect |
| still reachable | Pointed to at exit, not freed | Usually harmless |

## Memcheck or AddressSanitizer?

| | Memcheck | [[address-sanitizer-output\|ASan]] |
|---|---|---|
| Recompile | No | Yes |
| Uninitialized reads | Yes | No |
| Stack and global array overruns | Mostly missed | Caught |
| Speed | Much slower | Moderate slowdown |

Run both, as separate builds: Valgrind on an ASan binary does not work.

## Pitfalls

- Expecting it to catch `int a[4]; a[4] = 1;` on the stack: it usually will not.
- Optimized builds give confusing lines and can hide uninitialized use.
- Long suppression files that bury real errors.
- It cannot run bare-metal firmware; test portable logic on the host.
- Its other tools are separate: `--tool=helgrind` (threading), `--tool=massif` (heap profile).

## Related

- [[address-sanitizer-output]]
- [[sanitizers]]
- [[memory-corruption-symptoms]]
- [[procedure-find-memory-leak]]
- [[malloc-free-rules]]
