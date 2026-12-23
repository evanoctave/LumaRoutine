---
id: tb-1-04-dynamic-memory-management-solutions
title: "Solutions — Dynamic memory management"
type: doc
domain: c
tags: [malloc, heap, allocator, fragmentation, ownership, asan, solutions]
updated: 2026-12-23
---

# 1.04 — Dynamic memory management: solutions

Worked solutions to [the exercises](../exercises.md). Source files are in this directory:
`make test` builds and runs the tested ones, `make SAN=1 test` repeats that under
AddressSanitizer and UndefinedBehaviorSanitizer. Printed tool output comes from gcc 13.3,
glibc 2.39 and Valgrind 3.22 on Linux x86-64. The lab has its own solution in
[`lab/`](lab/NOTES.md).

## Exercise 1 — classification

| # | Answer | Reason |
|---|---|---|
| 1 | **D** | `free` of a null pointer is defined to do nothing. |
| 2 | **U** | Whether `malloc(0)` returns non-null is implementation-defined. Where it does, the branch is taken and writes into a zero-byte object, which is undefined. A test for `NULL` is not a test for "has room for one byte". |
| 3 | **I** (C11) | `realloc(p, 0)` is implementation-defined in C11 (free and return `NULL`, or return a new small object). C17 declares it obsolescent and C23 makes it undefined. Assigning the result straight back to `p` is also the leak pattern on any implementation where `NULL` means "nothing was freed". |
| 4 | **U** | After `free(p)` the value of `p` is indeterminate (its object's lifetime ended), and using it, even only in `==`, is listed as undefined behaviour in the standard's Annex J. Compare before freeing. |
| 5 | **I** | `calloc` writes all-bits-zero. The standard does not promise that this represents a null pointer or `0.0`. |
| 6 | **U** | `free` requires exactly a value returned by an allocation function; `a + 1` is not one. (If `malloc` failed, computing `a + 1` is already undefined.) |
| 7 | **U** | A successful `realloc` ends the lifetime of the old object. `old` is dangling even if `grown` has the same numeric address. |
| 8 | **B** | Unsigned multiplication wraps by definition, so the allocation itself is well-defined. If `n > SIZE_MAX / sizeof *v` the block is far too small and the loop then writes out of bounds, which is undefined. Check `n` first or use `calloc(n, sizeof *v)`. |

Fragment 5 prints "zeroed" on x86-64 and on Arm (32 and 64 bit), Linux, macOS and bare
metal, because null pointers are all-zero bits there and the floating-point format is IEEE
754, in which all-zero bits are `+0.0`. The standard guarantees neither.

## Exercise 2 — predict the output

```text
A: 0 7 9
B: 2
C: <indeterminate>
```

- **A.** `calloc` zeroed `w[0]`; `realloc` preserves the first `4 * sizeof(int)` bytes, so
  `w[1]` is still 7; `w[4]` was assigned.
- **B.** `w` is a pointer, not an array: `sizeof w / sizeof w[0]` is `8 / 4 = 2` here (1 on a
  32-bit target). The number of elements in an allocated block cannot be recovered from the
  pointer.
- **C.** `realloc` does not zero the bytes it adds, and `calloc`'s zeroing applied only to the
  original four elements. The value is indeterminate. A run on the test machine printed
  `C: 0`, which proves nothing.

AddressSanitizer stays silent on line C: `w[5]` is inside the block. Valgrind reports it:

```text
==13782== Conditional jump or move depends on uninitialised value(s)
  ... (frames inside printf)
==13782==    by 0x10928F: main (e2.c:13)
==13782==  Uninitialised value was created by a heap allocation
==13782==    at 0x484DB80: realloc (...)
```

With `-Wall`, gcc warns on line B (`-Wsizeof-pointer-div`: "division 'sizeof (int *) /
sizeof (int)' does not compute the number of array elements"), and it is right. clang gives
the same warning. Neither says anything about line C. The file
[`ex02_predict_uninit.c`](ex02_predict_uninit.c) routes line B through a variable so that it
still builds under `-Werror`.

## Exercise 3 — first-fit trace

Block size needed is `16 + round_up(n, 16)`.

| Step | Call | Heap after the step | Free |
|---|---|---|---|
| 1 | `p1 = alloc(20)`, needs 48 | `[0..48) U` `[48..256) f` | 208 |
| 2 | `p2 = alloc(50)`, needs 80 | `[0..48) U` `[48..128) U` `[128..256) f` | 128 |
| 3 | `p3 = alloc(8)`, needs 32 | `... [128..160) U` `[160..256) f` | 96 |
| 4 | `p4 = alloc(40)`, needs 64 | `... [160..224) U` `[224..256) f` | 32 |
| 5 | `free(p2)` | `[0..48) U` `[48..128) f` `[128..160) U` `[160..224) U` `[224..256) f` | 112 |
| 6 | `p5 = alloc(30)`, needs 48 | `[0..48) U` `[48..96) U` `[96..128) f` `[128..160) U` `[160..224) U` `[224..256) f` | 64 |
| 7 | `p6 = alloc(60)`, needs 80 | unchanged; returns `NULL` | 64 |
| 8 | `free(p3)` | `[0..48) U` `[48..96) U` `[96..160) f` `[160..224) U` `[224..256) f` | 96 |
| 9 | `p7 = alloc(33)`, needs 64 | `[0..48) U` `[48..96) U` `[96..160) U` `[160..224) U` `[224..256) f` | 32 |
| 10 | `free(p4)` | `[0..48) U` `[48..96) U` `[96..160) U` `[160..256) f` | 96 |
| 11 | `p8 = alloc(60)`, needs 80 | `[0..48) U` `[48..96) U` `[96..160) U` `[160..256) U` | 0 |

At step 6 the 80-byte hole is split because the remainder, 32, is exactly the minimum. At
step 8 the freed block merges backward with `[96..128)`. At step 11 the remainder would be
16, below the minimum, so `p8` receives all 96 bytes.

Only step 7 fails: $T = 64$, $L = 32$, $F = 1 - 32/64 = 0.5$.

After step 11 the live blocks were requested as $20 + 30 + 33 + 60 = 143$ bytes and occupy
$48 + 48 + 64 + 96 = 256$ bytes. Internal fragmentation is $256 - 143 = 113$ bytes, 44 % of
the heap.

Step 9: the block is 64 bytes for a 33-byte request, so 31 bytes were not requested: 16 are
the header and 15 are rounding (33 rounded up to 48).

[`ex03_trace.c`](ex03_trace.c) runs the sequence on the chapter's allocator
(`make run-ex03`) and prints the same block maps.

## Exercise 4 — five defects

| # | Defect | Class | Trigger |
|---|---|---|---|
| 1 | first `malloc` unchecked | null dereference on failure | that allocation fails and the input is non-empty (`memcpy` into `NULL`) |
| 2 | `buf = realloc(buf, cap)` | leak, then null dereference | growth fails |
| 3 | one doubling assumed to be enough | heap buffer overflow | first line of 62 characters plus newline: `cap` goes from 16 to 32, then 63 bytes are copied |
| 4 | `len + n > cap` ignores the terminator | heap buffer overflow by one byte | input whose length equals `cap`, for example 15 characters plus a newline |
| 5 | `return NULL` when `len == 0` | leak | empty input |

Defects **1 and 2** have no symptom in an ordinary run with a small file, because allocations
do not fail there. Only fault injection (or a real shortage of memory) reveals them. Defects
3 to 5 need a particular input. Even then, 4 and 5 are usually silent without a tool: the
stray NUL lands in the allocator's rounding slack, and the leak is a few bytes. ASan shows
the first, LeakSanitizer or allocation counting the second.

The corrected function, its contract (the caller owns the result; empty input gives an empty
string; `NULL` means failure) and the tests are in
[`ex04_slurp_fixed.c`](ex04_slurp_fixed.c). The points to compare with yours:

- the growth condition is written `n + 1 > cap - len`, a subtraction that cannot wrap
  because `len < cap` holds, and it sits in a loop;
- `realloc` goes through a temporary, and all failures leave by one `fail:` label that frees
  the old block;
- the fault-injection test fails allocation 0, 1, 2, … in turn and asserts `NULL` and a live
  count of zero each time.

The exercise does not ask about read errors. A production version would also check
`ferror(in)` after the loop, so that an I/O error is not reported as a short file.

## Exercise 5 — `str_join`

Source and tests: [`ex05_str_join.c`](ex05_str_join.c). The structure is two passes:

1. add up the lengths, starting at 1 for the NUL, rejecting a `NULL` element and checking
   every addition against `SIZE_MAX` before performing it;
2. allocate once, then `memcpy` each piece at a cursor that only moves forward.

Ownership: the caller owns the result and releases it with `cnt_free` (with `free` if the
function used plain `malloc`).

Repeated `strcat` is the wrong tool because each call rescans the destination from the start
to find its end, which makes joining $k$ pieces quadratic in the total length, and it takes
no destination size.

## Exercise 6 — calculations

**1. Fragmentation.** $T = 96 + 32 + 256 + 64 + 48 = 496$ and $L = 256$, so
$F = 1 - 256/496 = 0.48$. The largest request that can succeed is $256 - 16 = 240$ bytes. A
100-byte request needs $16 + 112 = 128$. The 96 and 32 byte blocks are too small, so the
first request splits the 256-byte block and the second takes the other 128 exactly. The third
fails: **two succeed**. Then $T = 240$, $L = 96$ and $F = 1 - 96/240 = 0.60$.

**2. Pool size.** Peak backlog is $(200 - 120) \times 0.5 = 40$ blocks. With 25 % margin, 50
blocks, so $50 \times 48 = 2400$ bytes. The assumption to verify is that the consumer really
sustains 120 per second *during* a burst (a higher-priority task or a flash write can stall
it), and that bursts are far enough apart to drain: 40 messages take $40/120 = 0.33$ s.
Measure the pool's low-water mark in the running system under worst-case load. (The fluid
model also ignores one-message rounding effects, which the margin covers.)

**3. Size classes.**

| Request | Block | Wasted | Waste / consumed |
|---|---|---|---|
| 20 | 32 | 12 | 37.5 % |
| 33 | 64 | 31 | 48.4 % |
| 65 | 128 | 63 | 49.2 % |
| 100 | 128 | 28 | 21.9 % |
| 128 | 128 | 0 | 0 % |

Total: 346 bytes requested, 480 consumed, $134/480 = 27.9$ % wasted. The 65-byte request is
served worst. If it dominated, first ask whether the object can lose one byte and fit the 64
class; otherwise add an 80-byte class, which wastes 15 of 80 bytes (19 %).

**4. glibc.**

| `n` | Chunk | Usable |
|---|---|---|
| 1 | 32 | 24 |
| 24 | 32 | 24 |
| 25 | 48 | 40 |
| 100 | 112 | 104 |
| 1000 | 1008 | 1000 |

A 40-byte node needs `round_up(48, 16) = 48` bytes, so a million nodes take 48,000,000 bytes,
of which $8/48 = 16.7$ % is not payload. A pool of 40-byte blocks takes 40,000,000 bytes. That
assumes the pool aligns to 8; one that rounds every block to `alignof(max_align_t) = 16`, as
the lab's does, would use 48 bytes per block and save nothing.

## Exercise 7 — reading the report

1. **Use after free**, a **read of 8 bytes**.
2. **`next`.** The region is 16 bytes, one `struct node`; the access is 8 bytes into it and 8
   wide. `value` is at offset 0, four bytes of padding follow, and `next` is at offset 8.
3. They form a loop whose *increment* expression reads the block that the body has just
   freed. A `for` statement evaluates `n = n->next` after the body:

```c
for (struct node *n = head; n != NULL; n = n->next) {   /* line 37 */
    node_release(n);                                    /* line 38 */
}
```

4. Save the link before releasing the node:

```c
static void list_destroy(struct node *head)
{
    while (head != NULL) {
        struct node *next = head->next;
        node_release(head);
        head = next;
    }
}
```

5. The program is undefined, so both outcomes are allowed; the difference is what each
   `free` does with the block. An allocator may store anything it likes in a freed block.
   glibc's per-thread cache writes its own list link into bytes 0–7 and a check key into
   bytes 8–15, which is where `next` was, so the loop follows a meaningless pointer and
   faults. Valgrind replaces `free` with one that leaves the contents alone and holds the
   block back, so the stale `next` still reads correctly and the program finishes. You want the
   loud outcome: a crash fails the test, while a clean exit hides the bug. Better than either
   is a tool that reports *and* fails: ASan does so by default, Valgrind with
   `--error-exitcode=1`.
6. It identifies the object: a block created by `list_push`, so a list node, whatever alias
   was used to touch it. No tool can tell you what the program *intended*: who was supposed to
   own the block, or where it should have been released.

Source: [`ex07_report_source_buggy.c`](ex07_report_source_buggy.c); `make ex07-report`
reproduces the report.

## Exercise 8 — `aligned_malloc`

Source and tests: [`ex08_aligned_malloc.c`](ex08_aligned_malloc.c). Over-allocate
`size + sizeof(void *) + align - 1` bytes, take the first aligned address at or after
`raw + sizeof(void *)`, and store `raw` immediately before it. The slot is written and read
with `memcpy`, because for `align < alignof(void *)` it may be misaligned and an access
through a `void **` would be undefined. The two overflow cases are checked before `malloc`
is called.

1. Worst case overhead: `sizeof(void *) + align - 1`, that is `align + 7` bytes on a 64-bit
   target, plus `malloc`'s own header and rounding.
2. The returned pointer is not the value `malloc` returned, and `free` accepts only that
   value. glibc 2.39, tried on this scheme, aborts with `free(): invalid pointer` when the
   user pointer is not 16-byte aligned (`align` 1 or 8), and with
   `double free or corruption (out)` when it is (16 and up): it then reads the saved `raw`
   pointer as if it were a chunk size. Neither message is guaranteed, and it might not abort
   at all on another allocator.
3. With `align = 64`, `size = s` and `raw` ending in `0x10` (take `raw = 0x1010`):

```text
0x1010            0x1038      0x1040                       0x1040 + s        end
  | 40 unused      | raw=0x1010 | s user bytes (aligned 64) | 23 unused         |
  raw                            returned pointer
  <--------------- s + 8 + 63 = s + 71 bytes ----------------------------------->
```

## Exercise 9 — `ff_realloc`

Source and tests: [`ex09_ff_realloc.c`](ex09_ff_realloc.c), which includes `ffalloc.c` to
reach the private block layout. Three cases, tried in this order:

1. **Shrink or same size.** If the tail can form a block, give it a header marked used and
   pass it to `ff_free`, which reuses the tested coalescing code.
2. **Grow in place.** Find the free-list link that points at the block starting where this one
   ends. If it exists and the two are large enough, unlink it and split off any remainder.
3. **Move.** Allocate; only if that succeeded, copy the old payload and free the old block.

`size == 0` returns `NULL` and leaves the block allocated. The reason: any other choice makes
`NULL` mean "freed" in one case and "failed, still yours" in another, which is the ambiguity
that got `realloc(p, 0)` removed from the standard's defined behaviour. A caller who wants to
free calls `ff_free`.

**Order in the move case: allocate, copy, free.** Freeing first and then allocating loses the
data if the allocation fails, and the new block may overlap the old one (after coalescing),
so that splitting writes a header into bytes not yet copied and `memcpy` gets overlapping
arguments. Allocate, free, copy reads a freed block: it happens to survive in this
single-threaded allocator, but a real `free` may write into the block or hand it to another
thread. Copying before allocating is impossible.

## Exercise 10 — a memory policy

One defensible design. Sizes marked *assumed* must be replaced by measurements.

| Item | Strategy | Size | When it runs out |
|---|---|---|---|
| a | `static const` table, placed in flash | 0 bytes of RAM (12 × an assumed 32 bytes = 384 bytes of flash) | cannot: fixed at build time |
| b | arena filled at boot, never reset | 4 KiB | boot fails over to built-in defaults and reports it |
| c | fixed-block pool plus a queue of block pointers | 96 × 24 = 2304 bytes, plus 96 × 4 = 384 | drop the new sample and count it |
| d | one static buffer used with `snprintf` | 201 bytes | the line is truncated, detected from the return value |
| e | a static 8 KiB working region, shared with f | 8192 bytes | cannot: always reserved |
| f | a private scratch heap inside the region of e, reset after parsing | (the same 8192) | parsing fails at boot; defaults and a report |

Reasons against the alternatives:

- **a.** Anything dynamic adds a failure path for data that is known and constant.
- **b.** The shape is unknown, so static structures would have to assume the worst case of
  each node type; a pool fits only if every node has one size; the general heap offers
  `free`, which read-only data never needs. The 4 KiB comes from a limit the configuration
  format must state and the parser must enforce: at most 128 settings of 16 bytes (2048) plus
  at most 2048 bytes of strings.
- **c.** Peak backlog is $(2000 - 500) \times 0.05 = 75$ records; 96 adds 28 %. A heap is
  unbounded in time and unsafe in an ISR; an arena cannot release records one by one. Because
  records are consumed in order, a static single-producer single-consumer ring of 96 records
  is equally good and simpler: it needs no pointer queue.
- **d.** One line exists at a time, so any allocator is wasted machinery. Putting it on the
  stack would work but enlarges that task's stack.
- **e.** An 8 KiB request to a general heap once a week is exactly the large request that
  fragmentation defeats months later. Parsing happens only at boot and export only afterwards,
  so their lifetimes cannot overlap and one region serves both. State that rule in the code
  and assert it.

Measure: (b) the arena's `used` after boot; (c) the pool's low-water mark and the drop
counter; (d) a truncation counter; (e, f) the parser's peak use of the region, with the
largest allowed configuration file. Also check that bursts are at least
$75/500 = 0.15$ s apart, or the backlog accumulates beyond 75.

**5. Total.** $4096 + 2304 + 384 + 201 + 8192 = 15{,}177$ bytes, 23 % of 65,536. About 50 KiB
remain for three task stacks, interrupt stack, kernel objects and other globals.

**6. ISR safety.** Removing a block from the free list and adding one must be atomic with
respect to each other; an ISR that runs between "read the head" and "write the head" corrupts
the list. On a single core, save the interrupt mask, disable interrupts (PRIMASK, or raise
BASEPRI above the producer's priority), do the few instructions, and restore the saved mask.
A mutex is useless, since an ISR cannot block. The pointer queue needs the same care, or must
be a correct single-producer single-consumer ring.

**7. The library.** (i) If it accepts allocator callbacks, give it functions that allocate
from the region of e. (ii) Otherwise redirect its calls at link time
(`-Wl,--wrap=malloc,--wrap=free`, and the same for `calloc` and `realloc` if used) to
wrappers over a scratch arena in which `free` does nothing; reset the arena after parsing,
and make the wrappers stop the system if called after start-up. For proof, run
`arm-none-eabi-nm -u` on every object and fail the build if any object other than the
library's references an allocation function; and check the linker map to confirm that the C
library's own `malloc` (and `_malloc_r`) is not linked in at all. Remember that some `printf`
configurations pull it in.

**8. With 1 MiB** you would stop sharing the region between e and f, use larger margins and
allow a larger configuration. You would still keep the constants in flash and still use a
pool or ring for c: what decides those is determinism, interrupt safety and a bounded failure
mode, not the amount of RAM. A weekly allocation from a general heap would fail less often,
which makes the bug harder to find, not absent.

## Exercise 11 — a debugging allocator

[`ex11_dbg_alloc.c`](ex11_dbg_alloc.c) surrounds each block with 32-byte canary redzones,
keeps a bounded table of live blocks (64) with file and line, fills fresh blocks with `0xCD`,
and poisons freed blocks with `0xDD` before holding up to 8 of them in a FIFO quarantine.

1. **Not detected at all:** reads. An uninitialised read cannot be seen (the fill pattern
   only makes the failure repeatable), and neither can a use-after-free that only reads or an
   out-of-bounds read. A wild write that jumps over a redzone is missed too. Detecting these
   needs a check at every access, which only the compiler or a simulator can insert.
2. **When errors are reported:**

| Bug | This allocator | AddressSanitizer |
|---|---|---|
| overrun, underrun | at `dbg_free` of the block | at the offending instruction |
| double free | at the second `dbg_free`, while the block is still quarantined | at the second `free`, while quarantined |
| invalid free | at the call | at the call |
| write after free | when the block leaves quarantine, or at `dbg_flush` | at the write |
| leak | when `dbg_report` is called | at process exit (LeakSanitizer) |

3. **Cost per allocation:** 64 bytes of redzone plus one table record (32 bytes on a 64-bit
   host, statically reserved); up to 8 freed blocks withheld from the heap; time to fill
   `size + 64` bytes on allocation, to check 64 bytes and fill `size` on free, to verify
   `size` on eviction, and a linear search of at most 64 entries (72 when the pointer is not
   live).
4. **In a 32 KiB firmware debug build:** keep the canaries but shrink them (8 bytes each,
   preserving the 8-byte alignment of a 32-bit Arm), the fill patterns and a live/peak count;
   keep a small table if it fits; drop or minimise the quarantine, which withholds scarce
   memory. With no console, write an error code, the recorded file and line and the block
   address into a RAM region that survives reset (excluded from start-up zeroing), then
   execute a breakpoint instruction if a debugger is attached and reset otherwise; report the
   record after reboot.
