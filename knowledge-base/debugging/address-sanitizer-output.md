---
id: kb-address-sanitizer-output
title: "AddressSanitizer output"
type: note
domain: debugging
tags: [debugging, asan, sanitizers, memory]
difficulty: 2
status: draft
prerequisites: [kb-sanitizers, kb-reading-a-stack-trace]
next: [kb-valgrind-memcheck]
verified: false
updated: 2026-12-23
aliases: [ASan report]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# AddressSanitizer output

AddressSanitizer (ASan) is compile-time instrumentation in GCC and Clang that stops a program at the first invalid memory access and prints where it happened and where the memory came from. Build and link with `-g -fsanitize=address -fno-omit-frame-pointer`.

## A real report, annotated

`p = malloc(4 * sizeof *p); p[4] = 1;` with GCC 13.3 on x86-64 (trimmed):

```text
ERROR: AddressSanitizer: heap-buffer-overflow on address 0x502000000020
WRITE of size 4 at 0x502000000020 thread T0          <- what was done
    #0 ... in main a.c:5                             <- where
0x502000000020 is located 0 bytes after 16-byte region
    [0x502000000010,0x502000000020)                  <- which object
allocated by thread T0 here:
    #0 ... in malloc ...
    #1 ... in main a.c:3                             <- where it came from
SUMMARY: AddressSanitizer: heap-buffer-overflow a.c:5 in main
```

"0 bytes after" is the classic off-by-one. The shadow-byte dump below the report is rarely needed: `fa` marks a heap redzone, `fd` freed memory.

| Error name | Meaning |
|---|---|
| `heap-buffer-overflow` | Outside a `malloc` block |
| `stack-buffer-overflow`, `global-buffer-overflow` | Outside a local or static array |
| `heap-use-after-free` | Access after `free`; see the "freed by" trace |
| `stack-use-after-scope` | Pointer outlived its block |
| `attempting double-free` | Same block freed twice |
| `SEGV on unknown address` | Wild or null pointer |
| `LeakSanitizer: detected memory leaks` | Unfreed at exit (on by default on Linux) |

Options go in the environment: `ASAN_OPTIONS=abort_on_error=1` (get a core or debugger stop), `detect_stack_use_after_return=1`. In GDB, `break __asan_report_error` stops before the program exits.

## Pitfalls

- Only executed paths are checked. Feed it your tests and odd inputs.
- It cannot see every overflow: a wild index that jumps the redzone into another valid object passes, as does an overrun from one struct member into the next.
- It does not detect uninitialized reads; use [[valgrind-memcheck]] or Clang's MemorySanitizer.
- Cannot be combined with ThreadSanitizer in one build.
- Not available on a bare-metal Cortex-M build with the usual toolchain: test logic on the host.
- Add `-fsanitize=undefined -fno-sanitize-recover=all` so undefined-behaviour reports fail the test instead of scrolling past.

## Related

- [[sanitizers]]
- [[memory-corruption-symptoms]]
- [[valgrind-memcheck]]
- [[procedure-find-memory-leak]]
- [[malloc-free-rules]]
