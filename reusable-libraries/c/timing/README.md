---
id: lib-c-timing
title: eos_timing - ticks, timeouts, software timers, stopwatch and rate limiter
type: doc
domain: embedded
tags: [library, timers, wraparound, token-bucket, scheduling]
verified: "make test, SAN=1, TSAN=1 and CC=clang test passed on Linux x86-64 (gcc 13.3, clang 18.1) on 2026-12-23; core sources cross-compiled for Cortex-M4; not run on hardware or macOS"
updated: 2026-12-23
---

# eos_timing - time without an operating system

## What it is / is not

The time-keeping pieces a bare-metal main loop needs: wraparound-safe tick arithmetic, timeout
objects, software timers (one-shot and periodic), an execution-time stopwatch and a token-bucket
rate limiter. You supply the clock as a function pointer.

It is **not** a scheduler or an RTOS (timer callbacks run when *you* call the process function),
not a driver for a hardware timer, and not a wall clock (no dates).

## The one idea: subtract, never compare

A 32-bit tick counter wraps to 0 (every 49.7 days at 1 kHz). Unsigned subtraction is modulo 2^32,
so a difference stays right across the wrap:

```text
since = 0xFFFFFFF0   now = 0x00000010   now - since = 0x20 (32 ticks, correct)
if (now >= since + 100)    /* WRONG near the wrap */
if (now - since >= 100)    /* right */
```

The valid range: an elapsed time must be under 2^32 ticks, and two instants being *ordered* must
be less than 2^31 ticks apart.

## Quick start

```c
#include "eos/timing.h"

static volatile uint32_t ms_ticks;              /* incremented by your 1 kHz tick interrupt */
static uint32_t read_ticks(void *ctx) { (void)ctx; return ms_ticks; }
static void blink(eos_timing_timer_t *t, void *ctx) { (void)t; (void)ctx; /* toggle LED */ }

static eos_timing_clock_t clk;
static eos_timing_timers_t timers;
static eos_timing_timer_t led;                  /* must outlive its time in the set */

int main(void)
{
    eos_timing_clock_init(&clk, read_ticks, NULL);
    eos_timing_timers_init(&timers, &clk);
    eos_timing_timer_init(&led, blink, NULL);
    eos_timing_timer_start_periodic(&timers, &led, 500);
    for (;;) {
        eos_timing_timers_process(&timers);
    }
}
```

On a host, link `eos_timing_host` and bind the clock with `eos_timing_host_clock_ms`
(`examples/timing_demo.c`). Tests use the fake clock (`eos_timing_fake_init`, `_set`,
`_advance`).

## API summary

`n` = armed timers. "Shared object" below means: the same object used from another context.

| Symbol | Purpose | Complexity | ISR-safe? |
|---|---|---|---|
| `eos_timing_elapsed`, `deadline_passed`, `compare`, `until` | tick arithmetic (inline) | O(1) | yes |
| `eos_timing_clock_init`, `now` | bind and read a clock | O(1) | yes, if your clock function is |
| `eos_timing_timeout_start`, `restart`, `expired`, `remaining` | "has this long passed?" | O(1) | yes, one context per object |
| `eos_timing_timers_init`, `timer_init` | initialise | O(1) | start-up |
| `eos_timing_timer_start_once`, `start_periodic`, `stop` | arm and disarm | O(n) | only if no other context uses the set |
| `eos_timing_timer_is_active`, `overruns` | queries | O(1) | yes (may be momentarily stale) |
| `eos_timing_timers_process` | fire what is due | O(due + periodic due x n) | yes, callbacks then run in the ISR |
| `eos_timing_timers_next` | ticks until the next expiry | O(1) | only if no other context modifies the set |
| `eos_timing_stopwatch_init`, `reset`, `start`, `stop`, `record` | collect durations | O(1) | yes, one context per object |
| `eos_timing_stopwatch_stats` | count, last, min, max, mean | O(1), one 64-bit division | prefer not |
| `eos_timing_bucket_init`, `take`, `available` | rate limiting | O(1) | yes, one context per object |
| `eos_timing_fake_*` | test clock | O(1) | yes |
| `eos_timing_host_*` (`eos/timing_host.h`) | POSIX monotonic clock and sleep | O(1) | not for firmware |

Delays and periods of software timers are limited to `EOS_TIMING_TIMER_MAX_DELAY` (2^30 ticks).

## Design rationale

* **Timeouts store start + duration,** not a deadline, so any duration up to 2^32 - 1 works. The
  expiry is latched; otherwise a timeout polled forever would look unexpired again after the
  counter came round.
* **`compare` avoids `(int32_t)(a - b)`** because converting an out-of-range value to a signed
  type is implementation-defined in C11.
* **A sorted intrusive list** of caller-owned timers: no allocation, no fixed timer limit, and the
  common "nothing due" check is one comparison. Insertion is O(n). A timer wheel or a heap would
  insert faster but needs storage sized in advance; with a few dozen timers the list is enough.
* **No drift.** A periodic timer's next deadline is the previous *deadline* plus the period.
* **No bursts.** If `process` is late by whole periods, the callback runs once, the missed periods
  are added to the overrun counter, and the schedule keeps its phase. Firing a backlog of 1000
  callbacks after a stall would make the stall worse.
* **One clock read per `process` call,** and due timers are detached before any callback runs, so
  a callback that re-arms a timer with delay 0 cannot make the call loop forever.
* **Token bucket with lazy refill:** no timer needed. The fraction of a period already elapsed is
  carried over, so the long-term rate is exact.
* **The clock is a function pointer** so that firmware, host and tests share the code.

## Memory and performance

No globals and no heap: `data` and `bss` are 0.

| Object (Cortex-M4) | Bytes |
|---|---|
| clock | 8 |
| timeout | 16 |
| timer | 28 |
| timer set | 16 |
| stopwatch | 40 |
| bucket | 24 |

Code size, for each of the four core sources:

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
    -Iinclude -I../common/include -c src/<file>.c -o <file>.o && arm-none-eabi-size <file>.o
```

| Source | Cortex-M4 text (arm-none-eabi-gcc 13.2.1, `-Os`) | Host text (gcc 13.3 x86-64, `-O0`) |
|---|---|---|
| `timing.c` | 200 | 1205 |
| `timing_timer.c` | 516 | 2631 |
| `timing_stopwatch.c` | 324 | 1231 |
| `timing_bucket.c` | 180 | 860 |

`timing_stopwatch.c` also needs `__aeabi_uldivmod` from libgcc for the mean; its size is not
included above. The core needs only `<stdint.h>`, `<stddef.h>` and `<stdbool.h>`.
`timing_host.c` needs POSIX and is not built for bare-metal (`Generic`) targets. Run-time cycle
counts were not measured.

## Concurrency and interrupt safety

No function locks or masks interrupts. Use each object from one context at a time.

* **Recommended:** the tick interrupt only increments the counter; the main loop calls
  `eos_timing_timers_process` and does all starting and stopping. Nothing needs protection.
* **`process` in the tick interrupt:** callbacks run at interrupt priority and must be short, and
  every `start`/`stop` on that set from the main loop must be wrapped in "disable that interrupt,
  call, restore".
* **Reading a 32-bit tick** is one atomic load on a 32-bit MCU if the variable is aligned and
  `volatile`. On 8- or 16-bit parts, mask the interrupt or read until two reads agree.

## Limitations

* The range rules above are not detected at run time. Exceed them and the answers are silently
  wrong.
* Tick granularity: a delay of `d` ticks lasts between `d - 1` and `d` tick periods.
* Timer accuracy depends on how often you call `process`.
* A timer object must stay alive while armed, and `timer_init` must not be called on an armed one.
* The stopwatch cannot measure anything shorter than one tick.
* No tickless-idle support beyond `eos_timing_timers_next`.

## Verification

Run in this directory on Linux x86-64 (2026-12-23), gcc 13.3.0 and clang 18.1.3:

| Command | Result |
|---|---|
| `make test` | passed: `test_timing` (50 tests), `test_timing_host` (3 tests) |
| `make SAN=1 test` | passed (ASan + UBSan) |
| `make CC=clang test` | passed |
| `make TSAN=1 test` | passed |
| `./build/timing_demo` | ran: 4 heartbeats, 5 rate-limited reports |
| the `arm-none-eabi-gcc` command above | all four sources compiled with no warnings |

The tests drive the fake clock across the `UINT32_MAX` wraparound and compare timers, stopwatch
and bucket with simple models using fixed seeds. **Nothing has run on a physical
microcontroller,** and nothing was built on macOS.

## Related

* `../common/` (status codes), `../log/` (give it a tick function for timestamps).

## Licence

MIT - see the repository `LICENSE`.
