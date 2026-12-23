---
id: lib-osal
title: "eos_osal - minimal OS abstraction layer"
type: doc
domain: systems
tags: [libraries, osal, rtos, posix, concurrency, mutex, semaphore]
updated: 2026-12-23
---

# eos_osal - a small OS abstraction layer: write the logic once, run it on the host, move it to an RTOS later

## What it is / is not

It is one header (`eos/osal.h`) with a mutex, a counting semaphore, threads, sleep, a monotonic
millisecond clock and a critical-section pair, plus two ports:

| CMake target | Port | Needs |
|---|---|---|
| `eos_osal` | POSIX (pthreads), Linux and macOS | hosted libc, POSIX threads and clocks |
| `eos_osal_noos` | single-threaded super-loop plus interrupts | freestanding C11 and four hooks you write |

It is **not** a scheduler or an RTOS, and it contains no FreeRTOS or Zephyr port.
[docs/PORTING.md](docs/PORTING.md) describes how such a port would map each call.

It allocates nothing itself; the caller owns every object. (The host's pthread library may
allocate internally, for example when creating a thread.)

## Quick start

```c
#include "eos/osal.h"

static eos_osal_sem_t ready;

static void worker(void *arg)
{
    *(int *)arg = 42;               /* written before the give ... */
    (void)eos_osal_sem_give(&ready);
}

int main(void)
{
    int result = 0;
    eos_osal_thread_t t;
    if (eos_osal_sem_init(&ready, 0, 1) != EOS_OK) { return 1; }
    if (eos_osal_thread_create(&t, NULL, worker, &result) != EOS_OK) { return 1; }
    const eos_status_t st = eos_osal_sem_take(&ready, 1000);   /* ... so visible after the take */
    (void)eos_osal_thread_join(&t);
    (void)eos_osal_sem_destroy(&ready);
    return ((st == EOS_OK) && (result == 42)) ? 0 : 1;
}
```

Build and run the tests and examples: `make test`, then `./build/osal_demo` (threads) or
`./build/osal_noos_superloop` (the no-OS port with a simulated timer interrupt).

## API summary

"ISR" answers "may an interrupt handler call it?" for the no-OS port. On the POSIX port nothing
here is async-signal-safe, so never call these from a signal handler.

| Function | Purpose | Blocks? | ISR (no-OS) |
|---|---|---|---|
| `eos_osal_mutex_init` / `destroy` | create, release | no | no |
| `eos_osal_mutex_lock` | acquire | POSIX: unbounded; no-OS: never (a held mutex is an error) | avoid |
| `eos_osal_mutex_trylock` | acquire or `EOS_ERR_BUSY` | no | yes, unlock before returning |
| `eos_osal_mutex_unlock` | release | no | yes, for its own lock |
| `eos_osal_sem_init` / `destroy` | create with initial and maximum count; release | no | no |
| `eos_osal_sem_give` | +1, `EOS_ERR_OVERFLOW` at the maximum | no | yes |
| `eos_osal_sem_take` | -1, waiting up to a timeout | up to the timeout | only with `EOS_OSAL_NO_WAIT` |
| `eos_osal_sem_count` | snapshot of the value | no | yes |
| `eos_osal_thread_create` / `join` | start; wait for the end | join: unbounded | no (no-OS: `EOS_ERR_UNSUPPORTED`) |
| `eos_osal_thread_name` | name given at creation | no | returns `""` |
| `eos_osal_yield` | let others run | no | no |
| `eos_osal_sleep_ms` | suspend the caller | yes | no |
| `eos_osal_now_ms` | monotonic ms, wraps after about 49.7 days | no | yes, if your tick hook is |
| `eos_osal_elapsed_ms` | wrap-safe `now - since` | no | yes, if your tick hook is |
| `eos_osal_critical_enter` / `exit` | global critical section, nests | POSIX: waits for the lock | yes |

All operations are O(1) apart from the time spent waiting. Mutexes and semaphores may be used
from any number of threads; `init` and `destroy` must not race with anything on the same object,
and each thread is joined by exactly one caller.

## Design rationale

* **Caller-owned structs, port chosen at compile time.** The alternative, opaque handles from a
  `create()` function, needs a heap or a fixed internal pool. The price is that every file of a
  program must be compiled for the same port, because the struct layouts differ.
* **Semaphore built from a mutex and a condition variable.** macOS implements neither unnamed
  POSIX semaphores (`sem_init`) nor `sem_timedwait`.
* **Timed waits keep a `CLOCK_MONOTONIC` deadline.** Where `pthread_condattr_setclock` exists
  the condition variable uses that clock too. macOS lacks it, so there the condition variable
  runs on the wall clock and every wake-up re-checks the monotonic deadline. The test target
  `test_osal_realtime_cond` forces that path on Linux.
* **Error-checking mutexes on the host.** A double lock returns `EOS_ERR_STATE` instead of
  hanging. Recursive mutexes were rejected: they hide unclear ownership, and FreeRTOS and Zephyr
  treat recursion differently (see PORTING.md).
* **`destroy` refuses a semaphore with blocked waiters.** POSIX leaves destroying such a
  condition variable undefined, and glibc hangs, so the port counts its waiters.
* **No-OS mutex = interrupt mask.** With one thread the only possible competitor is an interrupt
  handler, so keeping it out is the whole job.
* **No-OS `thread_create` fails.** Running the entry function immediately would appear to work
  until the first entry that loops forever.
* **Priority is a hint.** The POSIX port validates and ignores it; real-time scheduling classes
  need privileges, and host code must not depend on priorities for correctness.

## Memory and performance

`sizeof` on the two builds (measured with `nm -S` on an object file declaring arrays of those
sizes):

| Object | x86-64 Linux, POSIX port | Cortex-M4, no-OS port |
|---|---|---|
| `eos_osal_mutex_t` | 40 bytes | 8 bytes |
| `eos_osal_sem_t` | 104 bytes | 8 bytes |
| `eos_osal_thread_t` | 40 bytes (plus the thread's stack) | 1 byte (unused) |

Code size, `text` section (`data` 0 in all cases):

| File | Cortex-M4 `-Os` | x86-64 `-Os` |
|---|---|---|
| `src/osal_noos.c` | 405 bytes | 1101 bytes |
| `src/osal_posix.c` | hosted only | 3282 bytes (plus 44 bytes `bss`) |

Cortex-M4 command, run from this directory (arm-none-eabi-gcc 13.2.1):

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
  -Iinclude -I../common/include -c src/osal_noos.c -o /tmp/osal_noos.o
arm-none-eabi-size /tmp/osal_noos.o
```

Its only undefined symbols are the four `eos_osal_noos_*` hooks (checked with
`arm-none-eabi-nm -u`). Host figures used `gcc -std=c11 -Os` and `size`. No timing
measurements were made.

## Concurrency and interrupt safety

* A mutex, a semaphore give/take pair and `thread_create`/`join` order memory: what one side
  wrote before releasing is visible to the other after acquiring.
* A **critical section** means different things per port. No-OS: interrupts are masked, nothing
  else runs. POSIX: a process-wide recursive lock that only excludes other critical sections.
  Write code that relies on the weaker meaning.
* No-OS: never wait (`sem_take` with a timeout, `sleep_ms`) while holding a mutex or inside a
  critical section. Interrupts are masked, so neither the giver nor the tick can run and the
  wait never ends.
* No-OS mutexes and critical sections must be released in reverse order of acquisition.

## Limitations

* No FreeRTOS or Zephyr port. No priority inheritance control, recursive mutex, event flags,
  condition variable, message queue (see `eos_threadsafe`) or thread cancellation.
* Where timed waits use the wall clock (macOS), stepping the clock **backwards** during a wait
  delays that wake-up by the size of the step.
* The `trylock` and timeout behaviour of the no-OS port is polling; it does not save power
  unless your idle hook sleeps.
* Detecting a `join` of a never-created thread is best effort: it relies on a marker byte that
  uninitialised memory could happen to contain.
* The host stack-size hint is raised to at least 64 KiB, so host tests do not reveal stacks
  that are too small for a microcontroller.
* The CMake project has not been cross-compiled; only the single-file command above was.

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

Each runs three test programs: `test_osal` (20 tests), the same tests against the wall-clock
wait path (`test_osal_realtime_cond`) and `test_osal_noos` (18 tests with simulated interrupt
and tick hooks, including a seeded randomized comparison with a counter model). The
ThreadSanitizer suite (gcc) also passed 30 times in a row.

The Cortex-M4 compile and sizes above were run. **Not built or run on macOS or arm64, and not
run on any microcontroller or emulator.**

## Related

* [docs/PORTING.md](docs/PORTING.md) - FreeRTOS, Zephyr and bare-metal Cortex-M mapping.
* `c/threadsafe` - queues and counters built on this layer.
* Chapters `tb-2-07-concurrency-and-multithreading`, `tb-4-05-interrupts-and-exceptions`,
  `tb-4-17-rtos-fundamentals-and-freertos`, `tb-4-18-zephyr-rtos`.

## Licence

MIT (see the repository `LICENSE`).
