---
id: lib-threadsafe
title: "eos_threadsafe - concurrent queues and counters"
type: doc
domain: systems
tags: [libraries, concurrency, lock-free, atomics, queue, spsc]
updated: 2026-12-23
---

# eos_threadsafe - a blocking queue, a lock-free SPSC ring and atomic counters

## What it is / is not

This is a **hosted** library: it needs threads (the POSIX port of `eos_osal`), and its CMake
target is built only on Unix-like hosts. Nothing is allocated; you supply all storage.

| Header | Structure | Who may call it | Synchronisation |
|---|---|---|---|
| `eos/threadsafe_queue.h` | bounded blocking FIFO with timeouts and `close()` | any number of producers and consumers | mutex + 2 semaphores |
| `eos/threadsafe_spsc.h` | bounded ring | exactly one producer, one consumer | 2 atomics, wait-free |
| `eos/threadsafe_stats.h` | set of counters and high-water marks | anyone | one atomic per counter |

`eos/threadsafe.h` includes all three. It is **not** a lock-free multi-producer queue, not a
variable-length message buffer and not an inter-process queue.

The SPSC ring and the counters use no OS service and also compile freestanding for Cortex-M4
(compiled only, see Memory and performance).

## Quick start

```c
#include "eos/threadsafe.h"

static eos_threadsafe_queue_t q;

static void consumer(void *arg)
{
    int item;
    while (eos_threadsafe_queue_pop(&q, &item, EOS_OSAL_WAIT_FOREVER) == EOS_OK) {
        *(int *)arg += item;            /* ends when the queue is closed AND empty */
    }
}

int main(void)
{
    static int storage[4];
    int sum = 0;
    eos_osal_thread_t t;
    if (eos_threadsafe_queue_init(&q, storage, sizeof storage, sizeof storage[0]) != EOS_OK) {
        return 1;
    }
    if (eos_osal_thread_create(&t, NULL, consumer, &sum) != EOS_OK) { return 1; }
    for (int i = 1; i <= 10; i++) {
        (void)eos_threadsafe_queue_push(&q, &i, EOS_OSAL_WAIT_FOREVER);
    }
    (void)eos_threadsafe_queue_close(&q);   /* 1. no more pushes, wake everyone */
    (void)eos_osal_thread_join(&t);         /* 2. let the consumer drain and leave */
    (void)eos_threadsafe_queue_destroy(&q); /* 3. only now release */
    return (sum == 55) ? 0 : 1;
}
```

`examples/threadsafe_pipeline.c` uses all three structures together
(`make`, then `./build/threadsafe_pipeline`).

## API summary

Prefix `eos_threadsafe_` omitted.

| Function | Purpose | Complexity, blocking | ISR-safe? |
|---|---|---|---|
| `queue_init` / `destroy` | set up on your storage; release | O(1) | no |
| `queue_push` / `pop` | add, remove with a timeout | O(element), may block | no |
| `queue_try_push` / `try_pop` | same, never waiting for space or data (`EOS_ERR_FULL` / `EMPTY`) | O(element), short lock | no |
| `queue_close` | refuse pushes, wake all, keep items drainable | O(1) | no |
| `queue_count` / `capacity` / `is_closed` | snapshots | O(1) | no |
| `spsc_init` | power-of-two capacity, every slot usable | O(1) | before use |
| `spsc_push` / `pop` | producer side / consumer side | O(element), wait-free | yes |
| `spsc_count` / `capacity` | fill level (see header for its accuracy), size | O(1) | yes |
| `stats_init` | bind and zero an array of counters | O(n) | before use |
| `stats_add` / `inc` / `set` / `get` / `take` | update, read, read-and-zero | O(1), lock-free | yes |
| `stats_update_max` | high-water mark | lock-free CAS loop | yes |
| `stats_snapshot` / `reset` | all counters, one at a time | O(n) | yes |
| `stats_count` | number of counters | O(1) | yes |

Status codes are those of `eos/status.h`; bad arguments give `EOS_ERR_ARG`, a bad counter index
`EOS_ERR_RANGE`.

## Design rationale

### Blocking queue: reserve first, then lock

A push takes a unit of the `spaces` semaphore (a free slot is now reserved for it), copies under
the mutex, then gives `items`. A pop mirrors this. Waiting therefore never happens while the
mutex is held, and the mutex covers only one `memcpy`. A mutex plus two condition variables is
the other textbook design; it was rejected because the OSAL (like FreeRTOS) offers semaphores,
not condition variables.

### close(): a wake-up relay

Semaphores have no "wake everybody". `close` sets a flag under the lock and gives one extra unit
to each semaphore. Every thread that gets a unit and sees `closed` gives it straight back, so
the unit passes from waiter to waiter and every present and future caller gets through. This is
why each semaphore is created with room for `capacity + 1` units.

After `close`: pushes fail with `EOS_ERR_CLOSED` (also those that were blocked), pops drain the
remaining elements in FIFO order and then return `EOS_ERR_CLOSED`. A push that had already
stored its element under the lock before `close` took that lock has succeeded, and its element
is delivered. The alternative, discarding items at close, loses data silently.

### SPSC ring: the memory orderings, line by line

`head` counts pops, `tail` counts pushes. Both only increase (and wrap); the slot is
`counter & mask`. Each index has exactly one writer, which is why no lock or compare-and-swap is
needed. A `release` store that is read by an `acquire` load makes everything written before the
store visible after the load.

| Line | Operation | Order | Why this order, and what breaks if weaker |
|---|---|---|---|
| P1 | producer loads `tail` | relaxed | it is the only writer of `tail`; it reads its own last value |
| P2 | producer loads `head` | acquire | pairs with C4: the consumer has finished reading a slot before the producer reuses it. A stale value only causes a spurious "full" |
| P3 | `memcpy` into the slot | plain | the slot is outside `[head, tail)`: the consumer does not touch it |
| P4 | producer stores `tail` | release | publishes the element. Relaxed: the new `tail` could become visible before the bytes, and the consumer copies garbage |
| C1 | consumer loads `head` | relaxed | its only writer |
| C2 | consumer loads `tail` | acquire | pairs with P4: the element's bytes are visible. A stale value only causes a spurious "empty" |
| C3 | `memcpy` out of the slot | plain | the slot is inside `[head, tail)`: the producer does not write it |
| C4 | consumer stores `head` | release | hands the slot back. Relaxed: the producer could overwrite it while it is still being copied out |

`seq_cst` (the C default) would also be correct but adds a single global order that nothing here
needs and that costs extra barriers. x86 does not reorder store with store, so a missing
`release` can pass every test on a PC and fail on Arm; correctness rests on this argument, not
on the tests alone. `src/threadsafe_spsc.c` carries the same explanation next to the code.

The capacity must be a power of two so that masking stays continuous when the counters wrap.
`head` and `tail` sit on separate cache lines to avoid false sharing.

### Counters: relaxed everywhere

A counter publishes no other data, so only the atomicity of the read-modify-write matters.
The value type is 64-bit only where 64-bit atomics are always lock-free; otherwise 32-bit, so
that no hidden lock can deadlock an interrupt handler. `take` uses `atomic_exchange` so that an
increment racing with a report is counted exactly once.

## Memory and performance

| Object | x86-64 Linux | Cortex-M4 |
|---|---|---|
| queue object (plus `capacity * elem_size` storage) | 304 bytes | 52 bytes (with the no-OS OSAL types) |
| SPSC object (plus storage) | 192 bytes | 192 bytes; 20 with `-DEOS_THREADSAFE_CACHELINE=4` |
| counter set + each counter | 16 + 8 bytes | 8 + 4 bytes |

Code size, `text` section (`data` and `bss` 0):

| File | Cortex-M4 `-Os` | x86-64 `-Os` |
|---|---|---|
| `src/threadsafe_spsc.c` | 222 bytes (212 with cache line 4); calls `memcpy` | 500 bytes |
| `src/threadsafe_stats.c` | 344 bytes; no external calls | 643 bytes |
| `src/threadsafe_queue.c` | 950 bytes plus the OSAL; compile check only | 2152 bytes |

Cortex-M4 command, run from this directory for each file (arm-none-eabi-gcc 13.2.1):

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
  -Iinclude -I../common/include -I../osal/include -c src/threadsafe_spsc.c -o /tmp/spsc.o
arm-none-eabi-size /tmp/spsc.o
```

Host figures used `gcc -std=c11 -Os` and `size`. No throughput or latency was measured.

## Concurrency and interrupt safety

* **Queue:** every function except `init` and `destroy` may run concurrently with every other.
  Never call them from an interrupt handler or signal handler. Elements from one producer leave
  in the order it pushed them; no fairness among waiting threads is promised.
* **SPSC:** one producer context and one consumer context. A thread plus an interrupt handler
  both pushing are two producers, and the ring will be silently corrupted.
* **Counters:** any context. A snapshot is not one instant across counters.
* `try_push` / `try_pop` may report full/empty for a moment while another thread is in the
  middle of the opposite operation.

## Limitations

* No multicast, priorities, peek, batch transfer or reopening of a closed queue.
* `destroy` requires that all users have left; it cannot check that reliably.
* The queue with the no-OS port is not supported or tested: there is no thread to block for.
* `threadsafe_spsc.h`, `threadsafe_stats.h` (and so the umbrella header) do not compile as C++20
  with g++ 13, because `<stdatomic.h>` in C++ arrives only with C++23; both compile with
  `-std=c++23` (checked with `-fsyntax-only`). The queue header compiles as C++20.
* The Cortex-M4 results show that the files compile. Interrupt-to-main-loop use has not been
  run on any target.

## Verification

Run on 2026-12-23, Ubuntu 24.04, x86-64, gcc 13.3.0, clang 18.1.3. All passed:

```sh
make test
make SAN=1 test                 # AddressSanitizer + UndefinedBehaviorSanitizer
make TSAN=1 test                # ThreadSanitizer
make clean; make CC=clang test
make clean; make SAN=1 CC=clang test
make clean; make TSAN=1 CC=clang test
```

Three test programs: queue (17 tests), SPSC (9), counters (7). They include seeded randomized
comparisons with array models, multi-threaded stress runs that check exactly-once delivery and
per-producer order, close while threads are blocked or busy, timeouts, and counter wraparound.
The gcc suite passed 30 times in a row both plain and under ThreadSanitizer.

As a check that the SPSC stress test can see an ordering bug, a scratch copy with every
`acquire` and `release` replaced by `relaxed` was built with gcc `-fsanitize=thread`:
ThreadSanitizer reported a race and the test program exited non-zero.

**Not built or run on macOS or arm64, and not run on any microcontroller or emulator.** The
tests ran only on x86-64, whose strong memory ordering cannot exhibit some of the reorderings
the SPSC orderings guard against.

## Related

* `c/osal` (required), `c/common`.
* Chapters `tb-2-07-concurrency-and-multithreading`, `tb-4-05-interrupts-and-exceptions`,
  `tb-4-17-rtos-fundamentals-and-freertos`, `tb-6-02-processes-and-threads`.

## Licence

MIT (see the repository `LICENSE`).
