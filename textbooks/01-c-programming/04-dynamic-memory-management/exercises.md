---
id: tb-1-04-dynamic-memory-management-exercises
title: "Exercises — Dynamic memory management"
type: doc
domain: c
tags: [malloc, heap, allocator, fragmentation, ownership, asan, exercises]
updated: 2026-12-22
---

# 1.04 — Dynamic memory management: exercises

Eleven exercises for [chapter 1.04](README.md). Difficulty: ★ recall and direct application ·
★★ needs a careful trace or a short program · ★★★ needs design decisions or several ideas at
once · ★★★★ open-ended.

Rules that apply to every exercise:

- Work on paper first where the exercise says "by hand", then check with the compiler.
- Code must compile with `-std=c11 -Wall -Wextra -Wpedantic -Werror` under gcc and clang and
  run clean under `-fsanitize=address,undefined`.
- Unless an exercise says otherwise, assume 64-bit Linux: pointers and `size_t` are 8 bytes,
  `int` is 4 bytes, `alignof(max_align_t)` is 16.
- Every test you write must also assert that nothing leaked. Route allocation through the
  counting allocator of the chapter (`examples/cnt_alloc.h`) or one of your own.
- Solutions are in a separate directory (`solutions/`). Open it only after you have an answer
  you would defend.

---

## Exercise 1 — Defined, implementation-defined, undefined, or just wrong? (★, concept)

Classify each fragment as **(D)** well-defined and correct, **(I)** dependent on
implementation-defined behaviour, **(U)** undefined behaviour, or **(B)** well-defined by the
language but a bug. Give one sentence of justification that names the rule. Assume every
variable has been declared with a sensible type and that `<stdlib.h>` is included.

```c
/* 1 */  free(NULL);

/* 2 */  char *p = malloc(0);
         if (p != NULL) { *p = 'x'; }

/* 3 */  p = realloc(p, 0);              /* p came from malloc(32) */

/* 4 */  free(p);
         if (p == q) { puts("same block"); }

/* 5 */  struct rec { int *ptr; double ratio; };
         struct rec *r = calloc(1, sizeof *r);
         if (r != NULL && r->ptr == NULL && r->ratio == 0.0) { puts("zeroed"); }

/* 6 */  int *a = malloc(4 * sizeof *a);
         free(a + 1);

/* 7 */  char *old = buf;                /* buf came from malloc(10) */
         char *grown = realloc(buf, 100);
         if (grown != NULL) { old[0] = 'x'; }

/* 8 */  size_t n = read_count_from_file();
         int *v = malloc(n * sizeof *v);
         if (v != NULL) { for (size_t i = 0; i < n; i++) { v[i] = 0; } }
```

For fragment 5, also say on which platforms you would expect the message to be printed, and
whether the standard guarantees it.

---

## Exercise 2 — Predict the output (★, predict-output)

Without running it, write down what this program prints on lines A, B and C. For any line
whose output you cannot determine, say exactly why not, and say which tool from the chapter
would report the problem and which would not.

```c
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    int *v = calloc(4, sizeof *v);
    if (v == NULL) {
        return 1;
    }
    v[1] = 7;
    int *w = realloc(v, 8 * sizeof *w);
    if (w == NULL) {
        free(v);
        return 1;
    }
    w[4] = 9;
    printf("A: %d %d %d\n", w[0], w[1], w[4]);
    printf("B: %zu\n", sizeof w / sizeof w[0]);
    printf("C: %d\n", w[5]);
    free(w);
    return 0;
}
```

Then compile it with `-Wall`. What does the compiler say about one of these lines, and is it
right?

---

## Exercise 3 — Trace a first-fit heap by hand (★★, trace)

A first-fit allocator with the design of the chapter's worked example manages a heap of
exactly **256 bytes**:

- every block starts with a **16-byte header**; block sizes are multiples of **16**;
- a request for `n` bytes needs a block of `16 + round_up(n, 16)` bytes;
- the free list is ordered by address and the search takes the **first** block that fits;
- a block is split only if the remainder would be at least **32 bytes**; otherwise the caller
  gets the whole block;
- a freed block is merged immediately with a free neighbour on either side.

Starting from an empty heap (one free block of 256 bytes at offset 0), the program executes:

```text
 1. p1 = alloc(20)
 2. p2 = alloc(50)
 3. p3 = alloc(8)
 4. p4 = alloc(40)
 5. free(p2)
 6. p5 = alloc(30)
 7. p6 = alloc(60)
 8. free(p3)
 9. p7 = alloc(33)
10. free(p4)
11. p8 = alloc(60)
```

1. After every step, draw the heap as a list of blocks `[start..end) USED|free` and write the
   total number of free bytes.
2. Which calls, if any, return `NULL`? For each, give the total free bytes at that moment, the
   largest free block, and the fragmentation index $F = 1 - L/T$.
3. After step 11, how many bytes did the program ask for in its live blocks, how many bytes of
   heap do those blocks occupy, and what fraction of the heap is internal fragmentation?
4. Step 9 requests 33 bytes. How many bytes of the block it receives were not requested, and
   what is each of them used for?

Check your trace by building the allocator from `examples/` and printing its block map.

---

## Exercise 4 — Five defects in twenty lines (★★, debugging)

`slurp` is meant to read all remaining text from a stream and return it as one NUL-terminated
heap string that the caller frees. It has **five** distinct defects.

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *slurp(FILE *in)
{
    size_t len = 0;
    size_t cap = 16;
    char line[64];
    char *buf = malloc(cap);

    while (fgets(line, sizeof line, in) != NULL) {
        size_t n = strlen(line);
        if (len + n > cap) {
            cap *= 2;
            buf = realloc(buf, cap);
        }
        memcpy(buf + len, line, n);
        len += n;
    }
    if (len == 0) {
        return NULL;
    }
    buf[len] = '\0';
    return buf;
}
```

1. Find all five. For each one give the bug class from section 5 of the chapter, and a
   concrete input (or a concrete allocation failure) that triggers it.
2. Two of the defects produce no symptom at all in an ordinary run with a small text file.
   Which two, and what would eventually reveal each?
3. Write a corrected `slurp` and state its contract in a comment: who owns the result, and
   what the return value is for empty input and for failure.
4. Write tests that would have failed on the original for each defect. At least one test must
   use fault injection to fail each allocation in turn and assert that nothing leaks.

---

## Exercise 5 — `str_join` (★★, implementation)

Implement

```c
char *str_join(const char *const *parts, size_t count, const char *sep);
```

which returns a new heap string consisting of the `count` strings in `parts` with `sep`
between neighbours: `str_join({"a","b","c"}, 3, ", ")` gives `"a, b, c"`.

Requirements:

- exactly **one** allocation, of exactly the number of bytes needed;
- the caller owns the result; say so in the function comment, and say how it is released;
- `count == 0` returns an allocated empty string, so that `NULL` always means failure;
- `sep == NULL` means "no separator";
- a `NULL` element in `parts`, or `parts == NULL` with `count > 0`, returns `NULL` and
  allocates nothing;
- the length computation must not be able to wrap around `SIZE_MAX`;
- no `strcat` (explain in one sentence why repeated `strcat` would be the wrong tool here).

Write tests for: the normal case, one part, zero parts, empty strings among the parts, invalid
arguments, and allocation failure. Each test asserts the live allocation count at the end.

---

## Exercise 6 — Four calculations (★★, numeric)

1. **Fragmentation.** A heap's free list holds, in address order, blocks of 96, 32, 256, 64
   and 48 bytes, no two of them adjacent. Compute the total free space, the fragmentation
   index $F$, and, for a first-fit allocator with a 16-byte header and 16-byte alignment, the
   largest request (in payload bytes) that can succeed. How many consecutive 100-byte requests
   succeed before one fails, if nothing is freed in between and blocks are split with a
   32-byte minimum remainder? What is $F$ at the moment of that failure?

2. **Sizing a pool.** Messages arrive in bursts at 200 per second for at most 0.5 s. A
   consumer task processes 120 per second throughout. Each message occupies one pool block
   from arrival until it has been processed. Compute the minimum number of blocks, add a 25 %
   margin, and give the size of the pool's buffer if each block is 48 bytes. State one
   assumption in this calculation that you would verify by measurement, and how.

3. **Size classes.** An allocator serves requests from three pools with block sizes 32, 64
   and 128 bytes, always using the smallest block that fits. For the requests 20, 33, 65, 100
   and 128 bytes, compute the bytes requested, the bytes consumed, and the internal
   fragmentation as a percentage of the bytes consumed. Which single request is served worst,
   and what would you change if it were the most common one?

4. **glibc overhead.** On 64-bit glibc the chunk used for a request of `n` bytes is
   `max(32, round_up(n + 8, 16))` bytes. Compute the chunk size and the usable size
   (`chunk - 8`) for `n` = 1, 24, 25, 100 and 1000. A program allocates 1,000,000 list nodes of
   40 bytes each: how much heap do they occupy, and what percentage of it is not payload?
   How much would the same nodes occupy in a fixed-block pool with 40-byte blocks?

---

## Exercise 7 — Read the report, not the source (★★★, debugging)

A program was built with `-fsanitize=address -g` and produced the report below (start-up
frames, return addresses and the shadow-memory dump have been removed; nothing else was
changed). You are told only this about the source:

```c
struct node {
    int value;
    struct node *next;
};
```

```text
==10412==ERROR: AddressSanitizer: heap-use-after-free on address 0x502000000058 ...
READ of size 8 at 0x502000000058 thread T0
    #0 list_destroy ex07_report_source_buggy.c:37
    #1 main ex07_report_source_buggy.c:48

0x502000000058 is located 8 bytes inside of 16-byte region [0x502000000050,0x502000000060)
freed by thread T0 here:
    #0 free
    #1 node_release ex07_report_source_buggy.c:32
    #2 list_destroy ex07_report_source_buggy.c:38
    #3 main ex07_report_source_buggy.c:48

previously allocated by thread T0 here:
    #0 malloc
    #1 list_push ex07_report_source_buggy.c:21
    #2 main ex07_report_source_buggy.c:46

SUMMARY: AddressSanitizer: heap-use-after-free ex07_report_source_buggy.c:37 in list_destroy
```

Answer from the report alone:

1. Which bug class is this? Was the bad access a read or a write, and of how many bytes?
2. Which member of `struct node` was being accessed? Justify it from the numbers in the
   report.
3. The bad access is on line 37 and the `free` was reached through line 38, yet the access
   happened *after* the free. What kind of statement must lines 37–38 be for that to be
   possible? Write the three or four lines of `list_destroy` as you believe they look.
4. Write a correct `list_destroy`.
5. On the machine this exercise was written on (glibc 2.39), the same program built
   **without** the sanitizer died with a segmentation fault, while under Valgrind it reported
   the error, then ran on to its last line and exited normally. Explain how both outcomes
   are possible for one source file, in terms of what an allocator is allowed to do with the
   bytes of a freed block. Which of the two outcomes would you rather get from a test run,
   and why?
6. What does the "previously allocated by" trace tell you that is useful here, and what, in
   general, can no tool tell you about a leaked or misused block?

Only then open the source file named in the report (it is in the solutions directory) and
compare.

---

## Exercise 8 — `aligned_malloc` on top of `malloc` (★★★, implementation)

Using only `malloc` and `free` (no `aligned_alloc`, `posix_memalign` or `memalign`), implement

```c
void *aligned_malloc(size_t align, size_t size);
void  aligned_free(void *ptr);
```

Requirements:

- `align` may be any power of two from 1 to at least 4096; the returned address is a multiple
  of it; anything else is rejected with `NULL`;
- `size == 0` is rejected with `NULL`;
- the size computation cannot overflow;
- `aligned_free(NULL)` does nothing; `aligned_free(p)` releases everything that
  `aligned_malloc` allocated for `p`;
- the code contains no undefined behaviour **even when `align` is smaller than
  `alignof(void *)`** (think about what type of access you use for your bookkeeping).

Then answer in writing:

1. What is the worst-case number of extra bytes your scheme allocates for a given `align`?
2. Why can the pointer returned by `aligned_malloc` not be passed to `free`? What would glibc
   most likely print?
3. Draw the layout of one block for `align = 64` when `malloc` happened to return an address
   ending in `0x10`.

Tests must cover every power of two from 1 to 4096 with several sizes, write to every
requested byte (so the sanitizer can check the block really is that large), and assert the
live count.

---

## Exercise 9 — `realloc` for the worked-example allocator (★★★, implementation)

Add `ff_realloc` to the first-fit allocator in `examples/ffalloc.c`:

```c
void *ff_realloc(ff_heap_t *heap, void *ptr, size_t size);
```

Required behaviour:

- `ptr == NULL` behaves like `ff_alloc(heap, size)`;
- on failure it returns `NULL` and the original block is untouched and still allocated;
- on success the first `min(old, new)` payload bytes are preserved, and if the block moved the
  old one has been freed;
- **shrinking** never moves the block and returns the tail to the free list when the tail is
  large enough to be a block;
- **growing** happens in place, without copying, whenever the block that physically follows is
  free and large enough; only otherwise does it allocate, copy and free;
- you must decide what `size == 0` does, document it, and defend the choice in one paragraph;
- after every call `ff_check(heap)` still returns true.

Write tests for each bullet. For the in-place cases assert that the returned pointer equals
the original; for the failure case assert that the contents and the heap statistics are
unchanged.

Finally: in which order must the "move" case perform *allocate*, *copy* and *free*, and what
breaks for each of the other orders?

---

## Exercise 10 — A memory policy for a data logger (★★★, design)

You are writing firmware for a battery-powered data logger: a Cortex-M4 with **64 KiB of
RAM**, an RTOS, three tasks, and a required uptime of two years without reset. It handles
these kinds of data:

| # | Data | Facts |
|---|---|---|
| a | Sensor descriptors | exactly 12, known at build time, never change |
| b | Configuration | parsed once at boot from a text file of at most 2 KiB into a tree of settings whose shape is not known at build time; read-only afterwards |
| c | Sample records | 24 bytes each; produced in an interrupt handler in bursts of 2,000 per second lasting at most 50 ms; a task consumes 500 per second |
| d | Log lines | formatted text of at most 200 bytes, built and sent by one task, one at a time |
| e | Export buffer | 8 KiB, needed for a few seconds when the user requests an export, perhaps once a week |
| f | A third-party parser library | calls `malloc`/`free` internally, only while parsing the configuration |

Write a one-page design that states, for each of a–f:

1. the allocation strategy (static, allocate-at-init arena, scratch, fixed-block pool, general
   heap) and why the alternatives are worse **for that item**;
2. the size in bytes, with the calculation;
3. what happens when the memory runs out, and why that behaviour is acceptable;
4. how you would measure, on the running device, that the size is right.

Then answer:

5. What is the total, and what fraction of RAM is left for stacks and everything else?
6. Item c is touched by an interrupt handler and a task. What must be true of the allocator's
   operations for that to be safe, and how do you make it true on a single-core Cortex-M?
7. Item f wants a heap. Give two ways to let it have one without allowing the heap to
   fragment or fail after start-up, and say how you would **prove** in a build that nothing
   else calls `malloc`.
8. Which of your decisions would change if the RAM were 1 MiB? Which would not, and why?

---

## Exercise 11 — A debugging allocator (★★★★, open-ended)

Write a small debugging allocator, in portable C on top of `malloc`/`free`, that detects at
run time as many of the six bug classes of the chapter as you can **without** compiler
instrumentation. As a minimum:

- `dbg_malloc(size)` and `dbg_free(ptr)` record the source file and line of the caller;
- a buffer **overrun** and an **underrun** of a few bytes are detected no later than the
  `dbg_free` of that block, and `dbg_free` reports which of the two happened;
- a **double free** and an **invalid free** (a pointer the allocator never returned) are
  detected and distinguished from each other, without crashing;
- a **write after free** is detected for at least the most recently freed blocks;
- code that wrongly assumes fresh memory is zero fails deterministically;
- a **leak report** lists every block still live, with its size and where it was allocated;
- the allocator's own bookkeeping uses bounded memory, and it says so when the bound is
  reached instead of misbehaving.

Deliver the allocator, tests that provoke every detected error on purpose (your tests will
deliberately corrupt memory: make sure each corruption stays inside memory your allocator
owns, so the tests themselves remain free of undefined behaviour and pass under
AddressSanitizer), and a short written comparison:

1. Which of the six classes can your allocator not detect at all, and why not?
2. For the classes it does detect, when is the error reported relative to when it happened?
   Compare with AddressSanitizer for the same bug.
3. What does each feature cost in memory and time per allocation?
4. Which features would you keep in a firmware debug build with 32 KiB of heap, and how would
   you report an error on a device with no console?
