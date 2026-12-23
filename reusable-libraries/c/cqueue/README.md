---
id: lib-c-cqueue
title: eos_cqueue - fixed-capacity queue of fixed-size elements
type: doc
domain: c
tags: [library, queue, fifo, circular-buffer, event-queue, data-structures]
verified: "make test, make SAN=1 test, make CC=clang test and make TSAN=1 test passed on Linux x86-64 (gcc 13.3.0, clang 18.1.3) on 2026-12-23; src/cqueue.c compiled freestanding for Cortex-M4 with arm-none-eabi-gcc 13.2.1 and measured, not linked and not run; not run on hardware"
updated: 2026-12-23
---

# eos_cqueue - fixed-capacity queue of fixed-size elements

**What it is.** A first-in-first-out queue of *items* - events, commands, samples, messages:
any type whose size is fixed when the queue is created. It lives in an array you supply, holds
at most the number of elements you say, and copies elements in and out with `memcpy`. Besides
push and pop it has `push_front` for urgent items, indexed `peek_at`, a for-each helper and an
optional overwrite-oldest mode. No dynamic allocation, no global state, nothing blocks.
Freestanding: it needs only `<stddef.h>`, `<stdint.h>`, `<stdbool.h>` and `memcpy`.

**What it is not.** Not thread-safe or interrupt-safe by itself (see *Concurrency and interrupt
safety* for how to protect it). Not a byte stream (use `../ringbuf/`), not a priority queue
(`push_front` is the only way to jump the line), not growable. It has never run on a physical
microcontroller.

## Quick start

```c
#include <stdio.h>
#include "eos/compiler.h"
#include "eos/cqueue.h"

typedef struct { int id; float celsius; } sample_t;

int main(void)
{
    static sample_t storage[8];          /* an array of the element type */
    eos_cqueue_t q;
    sample_t s;

    if (eos_cqueue_init(&q, storage, sizeof storage[0], EOS_ARRAY_LEN(storage)) != EOS_OK) { return 1; }

    (void)eos_cqueue_push(&q, &(sample_t){1, 21.5f});        /* copied in; EOS_ERR_FULL if full */
    (void)eos_cqueue_push(&q, &(sample_t){2, 21.7f});
    (void)eos_cqueue_push_front(&q, &(sample_t){99, -1.0f}); /* jumps the queue */

    while (eos_cqueue_pop(&q, &s) == EOS_OK) {               /* prints 99, 1, 2 */
        printf("sample %d: %.1f\n", s.id, (double)s.celsius);
    }
    return 0;
}
```

A complete program is in `examples/event_queue.c`: an event queue feeding a main loop, with a
fault event that overtakes the ordinary ones. `make` builds it as `build/cqueue_event_queue`.

## API summary

Nothing blocks. "ISR-safe" for every function is the same answer: **only under the protection
described in *Concurrency and interrupt safety***, so the column is left out.

| Function | Purpose | Complexity |
|---|---|---|
| `eos_cqueue_init(q, storage, element_size, capacity)` | bind to storage; `EOS_ERR_ARG`, `EOS_ERR_OVERFLOW` | O(1) |
| `eos_cqueue_clear(q)` | remove everything | O(1) |
| `eos_cqueue_set_overwrite(q, enable)` | switch overwrite-oldest mode | O(1) |
| `eos_cqueue_push(q, &elem)` | append at the back; `EOS_ERR_FULL` | O(element_size) |
| `eos_cqueue_push_front(q, &elem)` | insert at the front (next to be popped); `EOS_ERR_FULL` | O(element_size) |
| `eos_cqueue_pop(q, &out)` | remove the oldest; `EOS_ERR_EMPTY` | O(element_size) |
| `eos_cqueue_discard(q)` | remove the oldest without copying; `EOS_ERR_EMPTY` | O(1) |
| `eos_cqueue_peek(q, &out)` | copy the oldest, keep it; `EOS_ERR_EMPTY` | O(element_size) |
| `eos_cqueue_peek_at(q, index, &out)` | copy element `index` (0 = oldest); `EOS_ERR_RANGE` | O(element_size) |
| `eos_cqueue_foreach(q, visit, context)` | call `visit` for each element, oldest first; returns number visited | O(count) calls |
| `eos_cqueue_count(q)` / `eos_cqueue_capacity(q)` / `eos_cqueue_element_size(q)` | queries | O(1) |
| `eos_cqueue_is_empty(q)` / `eos_cqueue_is_full(q)` | convenience predicates | O(1) |

Every `eos_status_t` function returns `EOS_ERR_ARG` for a NULL pointer or a control block that
was never initialised. The queries return 0 (and `is_empty`, `is_full` both true) in that case.

Overwrite mode (`eos_cqueue_set_overwrite(q, true)`): on a full queue `push` discards the
oldest element and appends the new one; `push_front` *replaces* the oldest element with the new
one. Either way the element that is given up is the oldest, and neither call returns
`EOS_ERR_FULL` any more.

## Design rationale

* **`front` + `count`, not two indices.** The queue stores the slot of the oldest element and
  the number of elements. "Empty" (`count == 0`) and "full" (`count == capacity`) are trivially
  distinct, every slot is usable, and the capacity can be any number - 10 events, 3 commands,
  whatever the application needs. The alternative used by `../ringbuf/` (free-running indices)
  would force a power-of-two capacity, which is an awkward restriction for a queue of structs.
  The price of `count` is that both pushing and popping modify it, which is the reason this
  queue cannot be shared without a lock (explained below). Different trade-off, different
  library: read the two side by side.
* **Elements are copied.** After `push` returns the queue has its own copy and the caller's
  variable can go out of scope; after `pop` the caller has its own copy and the slot can be
  reused. No pointer into the queue ever escapes (except inside `foreach`, see below), so there
  is no lifetime to get wrong. Because the copies are made with `memcpy`, the storage does not
  even need to be aligned for the element type. The cost is one copy of `element_size` bytes per
  operation; for large payloads, queue a pointer or an index into a pool instead.
* **Storage as `void *` plus `element_size` and `capacity`.** C has no generics; one compiled
  function serves every element type. Declaring the storage as an array of the element type
  (`T storage[N]`, `sizeof storage[0]`, `EOS_ARRAY_LEN(storage)`) gets size and alignment right
  without arithmetic. `init` rejects an `element_size * capacity` that overflows `size_t`. It
  cannot check that the array really is that large: that part of the contract is the caller's.
* **Wrap by comparison, not by `%`.** Slot numbers wrap with `if (slot == capacity)` rather
  than a modulo, because a general capacity would need a real division, which small cores
  without a divide instruction execute as a library routine.
* **`push_front` instead of priorities.** Most firmware needs exactly one kind of urgency: "this
  must be handled next". Inserting at the front is O(1) in a circular array. A full priority
  queue (a heap) would be a different data structure with different costs.
* **In overwrite mode `push_front` replaces the oldest element.** The mode means "when space
  runs out, the oldest element is the one to lose". The oldest element is the one at the front,
  which is exactly the slot the urgent element must occupy, so it is replaced in place. Dropping
  the newest element instead would contradict the mode; refusing with `EOS_ERR_FULL` would make
  the urgent path the only one that can fail.
* **`peek` + `discard`.** Lets a consumer look at the front element, try to act on it (send it,
  store it) and remove it only when that succeeded, without a pop-then-push-back dance.
* **`foreach` with a callback, pointer into the storage.** Iteration is for inspection
  (printing, counting, searching), where a copy per element would be waste, so the callback
  gets a pointer to the element in place. That pointer is aligned for the element type only if
  the storage is, and it is valid only during the callback. The callback must not modify the
  queue. When a copy is wanted, a plain loop over `eos_cqueue_peek_at(q, i, &out)` for
  `i < eos_cqueue_count(q)` does the same job.
* **A zero-filled control block is refused**, for the same reason as in `../ringbuf/`: code that
  runs before `init` gets `EOS_ERR_ARG` instead of a write through a NULL pointer.

## Memory and performance

RAM per instance: the control block plus `element_size * capacity` bytes of storage, all of
which hold elements. `sizeof(eos_cqueue_t)` is 24 bytes for Cortex-M4 and 48 bytes on x86-64
Linux (read from the compilers' output for a file containing `sizeof(eos_cqueue_t)`).

Code size, measured on 2026-12-23. Nothing is placed in `.data` or `.bss`; the only undefined
symbol in the object file is `memcpy`.

| Target, compiler, flags | text | data | bss |
|---|---|---|---|
| Cortex-M4, arm-none-eabi-gcc 13.2.1, `-Os` | 652 | 0 | 0 |
| x86-64, gcc 13.3.0, `-Os` | 1304 | 0 | 0 |

Exact commands (run in this directory; `$T` is a scratch directory from `mktemp -d`):

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
    -Iinclude -I../common/include -c src/cqueue.c -o $T/cqueue.o && arm-none-eabi-size $T/cqueue.o
gcc -std=c11 -Os -Iinclude -I../common/include -c src/cqueue.c -o $T/h.o && size $T/h.o
```

This proves that the file compiles freestanding for Cortex-M4 and how large it is. It was not
linked into a firmware image and not executed on a Cortex-M4 (neither a board nor QEMU).

Time: every operation is constant-time bookkeeping plus at most one `memcpy` of `element_size`
bytes; `foreach` makes one callback per element. There are no loops over the capacity and no
divisions. No timing was measured.

## Concurrency and interrupt safety

The queue is **not** safe to share between contexts on its own, not even between a single
producer and a single consumer. Here is the failure, with an interrupt handler that pushes and
a main loop that pops:

1. The main loop is inside `eos_cqueue_pop` and has loaded `count` (say 3) into a register.
2. The interrupt fires; its `eos_cqueue_push` stores `count = 4` and returns.
3. The main loop continues and stores its result, `count = 2`.

One element has vanished from the bookkeeping, although its bytes are in the array (a "lost
update"). This happens perhaps once in millions of events, and that is exactly why it must be
ruled out by construction. The rule: **every call on a shared queue runs with the other
contexts locked out.**

### Firmware: a critical section

Mask interrupts around each call, and restore the previous state instead of blindly enabling
them (the function may itself be called with interrupts already masked). On a Cortex-M, with
the CMSIS-Core intrinsics:

```c
#include "cmsis_compiler.h" /* __get_PRIMASK, __disable_irq, __set_PRIMASK */
#include "eos/cqueue.h"

static eos_cqueue_t events;

/* Callable from the main loop and from interrupt handlers. */
eos_status_t events_post(const void *event)
{
    uint32_t primask = __get_PRIMASK(); /* were interrupts already masked? */
    __disable_irq();
    eos_status_t status = eos_cqueue_push(&events, event);
    __set_PRIMASK(primask);             /* back to how it was */
    return status;
}

/* Called from the main loop. */
eos_status_t events_take(void *event)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    eos_status_t status = eos_cqueue_pop(&events, event);
    __set_PRIMASK(primask);
    return status;
}
```

This snippet was compiled for Cortex-M4 against the CMSIS header vendored in
`third_party/cmsis/core/` (compile only; never run). The interrupts stay masked for one queue
operation, that is, for a `memcpy` of one element plus a few instructions; keep elements small
if interrupt latency matters. Under an RTOS, the kernel's own queue or a mutex is usually the
better tool, because it can also block the consumer until an item arrives.

A handler that is the highest-priority user of the queue cannot itself be interrupted by
another user, so strictly it could skip the masking. Wrapping every access in the same two
functions is simpler to review and stays correct when priorities change.

### Host: a mutex

```c
#include <pthread.h>
#include "eos/cqueue.h"

static eos_cqueue_t jobs;
static pthread_mutex_t jobs_lock = PTHREAD_MUTEX_INITIALIZER;

eos_status_t jobs_post(const void *job)
{
    pthread_mutex_lock(&jobs_lock);
    eos_status_t status = eos_cqueue_push(&jobs, job);
    pthread_mutex_unlock(&jobs_lock);
    return status;
}

eos_status_t jobs_take(void *job)
{
    pthread_mutex_lock(&jobs_lock);
    eos_status_t status = eos_cqueue_pop(&jobs, job);
    pthread_mutex_unlock(&jobs_lock);
    return status;
}
```

Checked once by hand: these two functions, driven by two posting threads and one taking
thread, ran clean under ThreadSanitizer and delivered every job exactly once (scratch program,
not part of the test suite). A consumer that should sleep while the queue is empty adds a
condition variable signalled by `jobs_post`.

Compound operations need the lock around the whole sequence, not around each call: `peek`
followed by `discard`, a `count` check followed by a `push`, and the whole of `foreach`
(including everything the callback does).

If the data is a byte stream between exactly one producer and one consumer, `../ringbuf/` needs
no lock at all.

## Limitations

* Not thread-safe or interrupt-safe without external locking (above).
* Fixed capacity and fixed element size, both set at `init`.
* One `memcpy` of the whole element per push, pop and peek.
* The element passed to `push` / `push_front` must not point into the queue's own storage
  (for example a pointer received in a `foreach` callback): `memcpy` on overlapping memory is
  undefined.
* `init` cannot verify that the storage is really `element_size * capacity` bytes long.
* Overwrite mode does not count how many elements were discarded; check `eos_cqueue_is_full()`
  before pushing if you need to know.
* No blocking, no notification, no priorities beyond `push_front`.
* Teaching-grade and tested as described below, but not certified for safety-critical use.

## Verification

All of the following were run on 2026-12-23 on Linux x86-64 (gcc 13.3.0, clang 18.1.3,
CMake 3.28.3, arm-none-eabi-gcc 13.2.1). Not built on macOS or arm64. Not run on hardware or in
QEMU.

| Command | Result |
|---|---|
| `make test` | 1/1 CTest test passed |
| `make SAN=1 test` (ASan + UBSan) | 1/1 passed |
| `make CC=clang test` | 1/1 passed |
| `make TSAN=1 test` | 1/1 passed (the test is single-threaded, so this only shows the build works under ThreadSanitizer) |
| Cortex-M4 freestanding compile | compiled without warnings; size above |

`test_cqueue` runs 25 unit tests with 2 130 009 checks: every error return, NULL and
zero-filled control blocks, size overflow at `init`, capacity 1, element sizes 1 and 3 and a
padded struct, wraparound with a capacity that is not a power of two, `push_front` at every
position, overwrite mode for both push directions, `foreach` order and early stop, and a
randomized test (fixed seeds, 10 scenarios of 20 000 operations over capacities 1, 2, 3, 7, 16
with overwrite off and on) compared after every step against a flat-array model.

Check that the tests can fail (done once, by hand, in a scratch directory): 12 single-line
faults were injected into `cqueue.c` one at a time (wrong wrap in either direction, off-by-one
in the slot calculation, wrong element sacrificed in overwrite mode, missing overflow check and
others); the unit tests, built with AddressSanitizer, failed for all 12.

## Related

* Textbook: `tb-1-10-data-structures-in-c`, `tb-1-02-pointers-arrays-strings` (`void *`,
  `memcpy`), `tb-4-05-interrupts-and-exceptions` (critical sections),
  `tb-2-07-concurrency-and-multithreading` (mutexes, lost updates).
* Libraries: `../ringbuf/` (byte stream, lock-free for one producer and one consumer),
  `../common/` (status codes, `EOS_ARRAY_LEN`).

## Licence

MIT - see the repository `LICENSE`.
