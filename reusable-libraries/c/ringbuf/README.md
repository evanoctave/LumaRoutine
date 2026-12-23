---
id: lib-c-ringbuf
title: eos_ringbuf - byte ring buffer over caller-supplied storage
type: doc
domain: c
tags: [library, ring-buffer, fifo, lock-free, spsc, interrupts, zero-copy, atomics]
verified: "make test, make SAN=1 test, make CC=clang test and make TSAN=1 test passed on Linux x86-64 (gcc 13.3.0, clang 18.1.3) on 2026-12-23; src/ringbuf.c compiled freestanding for Cortex-M4 with arm-none-eabi-gcc 13.2.1 and measured, not linked and not run; not run on hardware"
updated: 2026-12-23
---

# eos_ringbuf - byte ring buffer over caller-supplied storage

**What it is.** A first-in-first-out buffer for a stream of bytes, built on an array you supply.
It is the standard tool for decoupling something that produces bytes at its own pace (a UART
receive interrupt, a DMA transfer, a socket) from something that consumes them later (a parser
in the main loop). The capacity must be a power of two; in return every byte of the array is
usable and one producer and one consumer can share the buffer without a lock. It offers byte,
bulk and zero-copy access and an optional overwrite-oldest mode. No dynamic allocation, no
global state, nothing blocks. Freestanding: it needs only `<stddef.h>`, `<stdint.h>`,
`<stdbool.h>`, `<stdatomic.h>` and `memcpy`.

**What it is not.** Not a queue of items (use `../cqueue/` when the unit is a struct, not a
byte), not safe for several producers or several consumers, not a driver: it knows nothing
about any UART, DMA controller or chip. It has never run on a physical microcontroller.

## Quick start

```c
#include <stdio.h>
#include "eos/ringbuf.h"

int main(void)
{
    static uint8_t storage[64];                 /* power of two: 1, 2, 4, 8, ... */
    eos_ringbuf_t rb;
    uint8_t line[16];

    if (eos_ringbuf_init(&rb, storage, sizeof storage) != EOS_OK) { return 1; }

    (void)eos_ringbuf_put(&rb, 'h');                       /* one byte; EOS_ERR_FULL if full */
    size_t accepted = eos_ringbuf_write(&rb, "ello\n", 5); /* bulk; returns what fitted */
    size_t got = eos_ringbuf_read(&rb, line, sizeof line); /* returns what was there */

    printf("accepted %zu, read %zu: %.*s", accepted, got, (int)got, (const char *)line);
    return 0;
}
```

Two complete programs are in `examples/`: `line_reader.c` (bytes stored by a simulated receive
interrupt, lines assembled in the main loop, overruns counted) and `zero_copy.c` (filling and
draining through the region calls). `make` builds them as `build/ringbuf_line_reader` and
`build/ringbuf_zero_copy`.

## API summary

"Role" says which side may call the function when a producer and a consumer share the buffer
(see *Concurrency and interrupt safety*). Nothing blocks. "ISR-safe" means: may be called from
an interrupt handler, provided the handler is the one context that plays that role.

| Function | Purpose | Complexity | Role | ISR-safe |
|---|---|---|---|---|
| `eos_ringbuf_init(rb, storage, capacity)` | bind to storage; `EOS_ERR_ARG` unless capacity is a power of two | O(1) | before sharing | - |
| `eos_ringbuf_reset(rb)` | empty the buffer, both indices to zero | O(1) | exclusive access only | no |
| `eos_ringbuf_set_overwrite(rb, enable)` | switch overwrite-oldest mode | O(1) | exclusive access only | no |
| `eos_ringbuf_put(rb, byte)` | append one byte; `EOS_ERR_FULL` | O(1) | producer | yes |
| `eos_ringbuf_get(rb, &byte)` | remove oldest byte; `EOS_ERR_EMPTY` | O(1) | consumer | yes |
| `eos_ringbuf_write(rb, data, len)` | append up to `len`; returns count accepted | O(len) | producer | yes |
| `eos_ringbuf_read(rb, out, len)` | remove up to `len`; returns count | O(len) | consumer | yes |
| `eos_ringbuf_peek(rb, offset, out, len)` | copy without consuming, starting `offset` bytes in | O(len) | consumer | yes |
| `eos_ringbuf_skip(rb, len)` | discard up to `len`; returns count | O(1) | consumer | yes |
| `eos_ringbuf_read_region(rb, &ptr)` | pointer + length of contiguous unread bytes | O(1) | consumer | yes |
| `eos_ringbuf_read_commit(rb, len)` | consume after using the region; `EOS_ERR_RANGE` | O(1) | consumer | yes |
| `eos_ringbuf_write_region(rb, &ptr)` | pointer + length of contiguous free space | O(1) | producer | yes |
| `eos_ringbuf_write_commit(rb, len)` | publish after filling the region; `EOS_ERR_RANGE` | O(1) | producer | yes |
| `eos_ringbuf_used(rb)` / `eos_ringbuf_free(rb)` | bytes stored / bytes of space | O(1) | either | yes |
| `eos_ringbuf_is_empty(rb)` / `eos_ringbuf_is_full(rb)` | convenience predicates | O(1) | either | yes |
| `eos_ringbuf_capacity(rb)` | capacity given at init | O(1) | any | yes |

Error convention: functions that return `eos_status_t` report `EOS_ERR_ARG` for a NULL pointer
or a control block that was never initialised. Functions that return a count return 0 in those
cases (a count cannot be negative, so there is no room for an error code; 0 is also the honest
answer to "how many bytes were transferred").

## Design rationale

### The problem every ring buffer has to solve

A ring buffer is an array plus two positions: where the next byte is written (`head`) and where
the next byte is read (`tail`). If both are kept in the range `0 .. N-1`, then `head == tail`
happens in two different situations - the buffer is empty, or the writer has gone all the way
round and the buffer is full - and the two cannot be told apart. There are three common ways
out.

| Design | Empty / full test | Usable bytes of an N-byte array | Capacity | Variables written by both sides |
|---|---|---|---|---|
| **Waste one slot**: indices in `0..N-1`, never let `head` catch `tail` | `head == tail` / `next(head) == tail` | N - 1 | any | none |
| **Count**: indices in `0..N-1` plus a `count` | `count == 0` / `count == N` | N | any | `count` (producer does `count++`, consumer `count--`) |
| **Free-running indices** (this library): indices count bytes forever, never reduced | `head - tail == 0` / `head - tail == N` | N | power of two | none |

*Waste one slot* is simple and lock-free for one producer and one consumer, but a 64-byte
array holds 63 bytes, and every reader of the code has to remember the off-by-one. The Linux
kernel's `circ_buf` helpers work this way.

*Count* uses every byte and any capacity, but `count` is modified by both sides with a
read-modify-write (`count++` is load, add, store). If an interrupt runs between the load and
the store, one update is lost and the buffer is corrupted from then on. A count-based buffer
therefore always needs a critical section or a mutex. `../cqueue/` uses this design, on purpose,
and documents the locking it needs.

*Free-running indices* is what this library does, and what the Linux kernel's `kfifo` does.

### How free-running indices work

`head` is the number of bytes ever written and `tail` the number of bytes ever read. Neither is
ever wrapped to the array size. Two operations turn them into something useful:

```c
used     = head - tail;            /* how many bytes are stored                 */
position = index & (capacity - 1); /* which array slot a given index refers to  */
```

Both rely on properties of unsigned arithmetic, and both deserve a closer look.

**The subtraction survives overflow.** The indices are `size_t`; sooner or later `head`
passes `SIZE_MAX` and starts again at 0 while `tail` is still a huge number. Unsigned arithmetic
in C is defined to be modulo 2^W (W = width of the type), so the difference is still right.
With 8-bit indices for illustration: `tail = 250`, eight bytes are written, `head = 258 mod 256
= 2`, and `head - tail = 2 - 250 = -248 mod 256 = 8`. Nothing special has to happen at the
overflow; the test `indices_survive_size_t_overflow` and half of the randomized scenarios start
the indices just below `SIZE_MAX` to prove it.

**Why the capacity must be a power of two.** The slot of an index is `index mod capacity`.
When the index overflows from 2^W - 1 to 0, the slots must continue in sequence, which is only
the case when the capacity divides 2^W, that is, when it is a power of two. With capacity 3 and
8-bit indices, index 255 maps to slot 0 and the next index, 0, maps to slot 0 again: a byte
would be overwritten. As a bonus, for a power of two `index mod capacity` equals
`index & (capacity - 1)`: one AND instruction instead of a division (many small cores have no
divide instruction at all).

**Why every byte is usable.** `used` ranges over the N + 1 values 0 .. N and all of them are
distinct numbers, so "empty" (0) and "full" (N) need no reserved slot and no extra flag. The
largest supported capacity is the largest power of two that fits in a `size_t`, 2^(W-1).

**Why it needs no lock for one producer and one consumer.** `head` is written only by the
producer and `tail` only by the consumer. There is no variable that both sides modify, so there
is no read-modify-write that could be torn apart. Details and limits are in *Concurrency and
interrupt safety*.

### Other decisions

* **Caller-supplied storage, public struct.** The control block and the array are ordinary
  objects you place wherever you want (static, stack, inside another struct). Nothing is
  allocated or freed.
* **Bulk calls return a count, they do not fail.** A partial write is normal for a stream
  (the rest is sent later), so `write`/`read`/`peek`/`skip` clamp and tell you how much they
  did. The single-byte calls return a status because there is no "partial" for one byte.
* **`skip` clamps, the commits are strict.** `skip(n)` means "discard up to n". A commit
  finishes a zero-copy transfer whose length the caller decided, so a length larger than what is
  there is a bug in the caller and is reported as `EOS_ERR_RANGE` without changing anything.
* **`peek` takes an offset.** A frame parser wants to look at a length field in the middle of
  the unread data before deciding whether the whole frame has arrived. `offset = 0` is the plain
  "look at the front".
* **Regions are contiguous by definition.** Data that wraps around the end of the array is
  offered as two regions, one per call. Returning both at once (an I/O vector) was rejected to
  keep the interface to a pointer and a length, which is what `read()`, `write()` and DMA
  registers take.
* **Overwrite is a mode of the buffer, not of each call.** "This buffer keeps the latest N
  bytes" is a property of what the buffer is for (a trace or history buffer), and code that
  writes into it should not have to know. The price is stated next to it everywhere: in this
  mode the producer also moves `tail`, so the lock-free guarantee is gone.
* **A zero-filled control block is refused.** A `static eos_ringbuf_t` that was never
  initialised has a NULL storage pointer. Every call checks for it, so an interrupt that fires
  before `init` gets `EOS_ERR_ARG` instead of writing through address 0. The cost is one load and
  one compare per call. It cannot catch an uninitialised block on the stack (random contents).
* **Two index types, chosen at build time.** See the next sections for what each costs and
  guarantees.

## Memory and performance

RAM per instance: the control block plus your array, of which every byte holds data.
`sizeof(eos_ringbuf_t)` is 20 bytes for Cortex-M4 and 40 bytes on x86-64 Linux, in both builds
(read from the compilers' output for a file containing `sizeof(eos_ringbuf_t)`).

Code size, measured on 2026-12-23. Nothing is placed in `.data` or `.bss`; the only undefined
symbol in the object file is `memcpy` (checked with `arm-none-eabi-nm -u`).

| Target, compiler, flags | Index type | text | data | bss |
|---|---|---|---|---|
| Cortex-M4, arm-none-eabi-gcc 13.2.1, `-Os` | plain (default) | 782 | 0 | 0 |
| Cortex-M4, arm-none-eabi-gcc 13.2.1, `-Os` | atomic (`-DEOS_RINGBUF_ATOMIC=1`) | 1056 | 0 | 0 |
| x86-64, gcc 13.3.0, `-Os` | plain (default) | 1530 | 0 | 0 |
| x86-64, gcc 13.3.0, `-Os` | atomic | 1905 | 0 | 0 |

Exact commands (run in this directory; `$T` is a scratch directory from `mktemp -d`):

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
    -Iinclude -I../common/include -c src/ringbuf.c -o $T/ringbuf.o && arm-none-eabi-size $T/ringbuf.o
# atomic build: the same command with -DEOS_RINGBUF_ATOMIC=1 added
gcc -std=c11 -Os -Iinclude -I../common/include -c src/ringbuf.c -o $T/h.o && size $T/h.o
```

This proves that the file compiles freestanding for Cortex-M4 and how large it is. It was not
linked into a firmware image and not executed on a Cortex-M4 (neither a board nor QEMU).

What the Cortex-M4 disassembly (`arm-none-eabi-objdump -d`) shows, because it matters for the
concurrency argument below:

* Plain build: each index read is one `ldr`, each index write one `str`. In
  `eos_ringbuf_put` the data byte is stored (`strb`) before the new `head` (`str`).
* Atomic build: the same loads and stores, plus a `dmb ish` memory-barrier instruction after
  each load of the other side's index and before each index store. The size difference comes
  from those barriers and from GCC keeping the three small index helpers as separate functions
  at `-Os` instead of inlining them.

Time: `put`, `get`, `skip`, the region calls and the queries are a few instructions with no
loop and no division. `write`, `read` and `peek` perform at most two `memcpy` calls. No timing
was measured.

On a multi-core host `head` and `tail` sit next to each other in the control block, so the
producer's and the consumer's cores keep invalidating each other's copy of the same cache line
("false sharing"). Padding them apart would make it faster there and waste RAM on a
microcontroller; this library chooses the small layout.

## Concurrency and interrupt safety

### The contract

The buffer may be shared, without any lock and without masking interrupts, by **exactly one
producer context and exactly one consumer context**:

* the producer is the only context that calls `put`, `write`, `write_region`, `write_commit`;
* the consumer is the only context that calls `get`, `read`, `peek`, `skip`, `read_region`,
  `read_commit`;
* overwrite mode is off;
* `init` has completed before the second context starts using the buffer.

A "context" is something that can be interrupted by, or run at the same time as, the other one:
the main loop, an interrupt handler, an RTOS task, a thread. Typical pairs: receive interrupt
(producer) and main loop (consumer); main loop (producer) and transmit interrupt (consumer); two
threads.

Either side may call `used`, `free`, `is_empty`, `is_full`. While the other side is active
the answer is a snapshot that can only err in the safe direction: the consumer may see fewer
bytes than there are by now, the producer may see less free space than there is by now.

### Why it holds

1. Each index has one writer. The producer writes `head` and only reads `tail`; the consumer
   writes `tail` and only reads `head`.
2. The two sides never touch the same array slot. The producer writes only into free slots
   (from `head` up to `tail + capacity`); the consumer reads only unread slots (from `tail`
   up to `head`).
3. Order of the two steps. The producer first copies the bytes into the array and *then*
   stores the new `head`; until that store the consumer does not know the bytes exist. The
   consumer first copies the bytes out and *then* stores the new `tail`; until that store the
   producer does not reuse the slots.
4. A stale index is harmless. If the consumer reads `head` just before the producer advances
   it, it sees fewer bytes and picks the rest up next time. Each function reads each index once
   into a local variable and works from that snapshot.

Point 3 is where the two builds differ, because "then" has to be true for the other side.

### Plain build (default): one core

The indices are `volatile size_t`. `volatile` makes each read in the source exactly one load
and each write exactly one store, so the compiler can neither keep an index in a register across
the point where an interrupt changes it nor read it twice within one operation.

`volatile` is **not** enough for point 3, and this is the classic mistake in hand-written ring
buffers. It orders volatile accesses only against other volatile accesses. The array is ordinary
memory, so the compiler is free to move the `memcpy` of the data after the store of `head`, and
an interrupt arriving in between would read bytes that are not there yet. The source therefore
puts a compiler barrier, C11 `atomic_signal_fence`, after each load of the other side's index
(acquire) and before each index store (release). It emits no instruction; it only restricts what
the compiler may reorder. It does nothing about reordering by the processor, which is why this
build is for one core only.

Use this build when producer and consumer share **one core** and can only interrupt or preempt
each other (interrupt handler and main loop, or tasks of a single-core RTOS). It additionally
requires that a `size_t` is loaded and stored by a single instruction, so that an interrupt can
never observe half an index. That is the case on 32-bit cores such as Cortex-M (see the
disassembly note above). It is not the case on 8-bit AVR, where `size_t` is 16 bits and takes
two instructions (general knowledge about that architecture; nothing was built for AVR here):
there, protect the calls with a critical section.

One thing should be said plainly. The C standard describes asynchronous interruption only
through `signal` handlers, and defines `atomic_signal_fence` in those terms. It promises nothing
about a hardware interrupt handler and a main loop. The plain build relies on how compilers and
single-core processors treat that case: an interrupt behaves like a signal, and word-sized loads
and stores are single instructions. This is the same footing that interrupt-driven C firmware
normally stands on. If you want acquire/release atomics instead, use the atomic build; on
Cortex-M4 it costs the 274 extra bytes shown above.

### Atomic build (`EOS_RINGBUF_ATOMIC=1`): several cores

On a multi-core machine the plain build is wrong: producer and consumer run truly
simultaneously, the C standard calls the unsynchronised access a data race (undefined
behaviour), and processors with weak memory ordering (ARM) may let the other core see the new
`head` before the bytes it covers. With `EOS_RINGBUF_ATOMIC=1` the indices are C11
`atomic_size_t`: an index is published with a *release* store and the other side's index is
read with an *acquire* load, which is precisely the guarantee point 3 needs - everything
written before the store is visible to whoever loads the stored value. Only loads and stores are
used, never compare-and-swap.

How to select it:

```sh
cmake -S . -B build -DEOS_RINGBUF_ATOMIC=ON      # CMake: propagates to everything linking eos_ringbuf
cc -DEOS_RINGBUF_ATOMIC=1 ...                    # by hand: for ringbuf.c AND every file including the header
```

The option changes the type of two struct members, so the library and all its users must agree;
mixing the two in one program is an error the linker will not report. From C++ the atomic header
declares the indices as `std::atomic<size_t>`; that this matches the C layout was checked only
by building and running a small C++20 program against the C object with g++ 13.3 and clang++ 18.1
on x86-64 (it is how these compilers implement both, not something C++20 promises).

### Not safe - use a critical section or a mutex

* **More than one producer, or more than one consumer.** This includes the same call made from
  both the main loop and an interrupt handler, and two interrupt handlers of different priority
  that both call `put`. Wrapping *all* producer calls in a critical section turns several
  producers back into one, and the consumer can then stay lock-free (likewise for consumers).
* **`reset`, `init`, `set_overwrite` while the other context is active.** They write both
  indices or the mode flag. A consumer that wants to drop pending input can call
  `eos_ringbuf_skip(rb, SIZE_MAX)`, which is an ordinary consumer operation.
* **Overwrite mode with a concurrent consumer.** The producer moves `tail`, so `tail` has two
  writers. Use overwrite mode from one context, or lock around every call.
* **Queries from a third context** (neither producer nor consumer) are memory-safe but can
  return a value outside `0..capacity`, because the two indices are read at different times.

## Limitations

* Capacity must be a power of two. A 100-byte need means a 128-byte array.
* One producer, one consumer; see above. No blocking, no notification: a consumer that wants
  to sleep until data arrives needs its own mechanism (a semaphore, a condition variable, an
  event flag).
* Overwrite mode reports nothing about how much was discarded. If lost data must be counted,
  compare `eos_ringbuf_free()` with the length before writing.
* `write_region` never offers space occupied by unread data, also in overwrite mode.
* The plain build depends on single-instruction `size_t` access (see above).
* No protection against a producer and consumer disagreeing about framing: this is a byte
  stream; message boundaries are the caller's business.
* Teaching-grade and tested as described below, but not certified for safety-critical use.

## Verification

All of the following were run on 2026-12-23 on Linux x86-64 (gcc 13.3.0, clang 18.1.3,
CMake 3.28.3, arm-none-eabi-gcc 13.2.1). Not built on macOS or arm64. Not run on hardware or in
QEMU.

| Command | Result |
|---|---|
| `make test` | 3/3 CTest tests passed |
| `make SAN=1 test` (ASan + UBSan) | 3/3 passed |
| `make CC=clang test` | 3/3 passed |
| `make TSAN=1 test` (ThreadSanitizer, gcc) | 3/3 passed |
| `cmake -DEOS_RINGBUF_ATOMIC=ON` build + `ctest` in a scratch directory | 3/3 passed (library atomic, `test_ringbuf_plain` covers the other build) |
| Cortex-M4 freestanding compile, both builds | compiled without warnings; sizes above |

The three CTest tests:

* `test_ringbuf` - 29 unit tests, 2 515 072 checks, linked against the library (plain indices
  by default): every error return, NULL and zero-filled control blocks, capacities 1 and
  2^(W-1), wraparound of the array, overflow of the indices, zero-copy regions, overwrite mode,
  `SIZE_MAX` lengths, and a randomized test (fixed seeds, 16 scenarios of 20 000 operations)
  compared after every step against a flat-array model.
* `test_ringbuf_atomic` - the same source compiled with `EOS_RINGBUF_ATOMIC=1`.
* `test_ringbuf_spsc` - one producer thread and one consumer thread (POSIX threads), atomic
  build, pushing 100 000 bytes through capacity 1, 2 000 000 through capacity 64 and 4 000 000
  through capacity 4096, each side choosing randomly among all the calls of its role. The
  consumer checks every byte against its position in the stream and both sides compare an
  order-sensitive checksum. Run 40 times in a row with gcc and 40 times with clang without a
  failure.

The C++ and README snippets were also checked once by hand: a small C++20 program linked
against the atomic C object ran under g++ and clang++, the Quick start compiled with `-Werror`
and printed the expected line, and both examples ran and exited 0.

Checks that the tests can fail (done once, by hand, in a scratch directory):

* `test_ringbuf_spsc.c` with its `#error` guard removed, built with `EOS_RINGBUF_ATOMIC=0`
  under ThreadSanitizer: about 30 data-race reports. This is the expected verdict on using the
  plain build from two threads.
* `eos_ringbuf_write` changed to publish `head` before copying the bytes: the stress test
  failed in 3 of 3 runs.
* 15 single-line faults injected into `ringbuf.c` one at a time: the unit tests (ASan + UBSan)
  failed for 13. The two survivors do not change behaviour (`offset > used` instead of
  `offset >= used` in `peek` gives a copy length of 0 anyway; `accepted = len` after
  `len = space` is the same value).

No test can show that the compiler barriers in the plain build are needed: that depends on what
a particular compiler decides to reorder. They rest on the argument above.

## Related

* Textbook: `tb-1-10-data-structures-in-c`, `tb-1-08-preprocessor-linkage-and-qualifiers`
  (`volatile`), `tb-4-05-interrupts-and-exceptions`, `tb-4-10-uart`, `tb-4-08-dma`,
  `tb-2-07-concurrency-and-multithreading` (atomics, data races).
* Libraries: `../cqueue/` (queue of fixed-size items, count-based design, needs locking),
  `../common/` (status codes, helper macros).
* Further reading: ISO C11, section 7.17 "Atomics `<stdatomic.h>`" and section 5.1.2.4
  "Multi-threaded executions and data races"; the Linux kernel's `kfifo` (`include/linux/kfifo.h`,
  the same free-running design) and the kernel document "Circular Buffers"
  (`Documentation/core-api/circular-buffers.rst`, the waste-one-slot design).

## Licence

MIT - see the repository `LICENSE`.
