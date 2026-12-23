---
id: tb-4-06-timers-and-pwm-lab
title: "Lab: a PWM planner and a software-timer pool"
type: lab
domain: embedded
tags: [timers, pwm, software-timers, lab]
difficulty: 3
status: draft
prerequisites: [tb-4-05-interrupts-and-exceptions]
next: []
verified: "Skeleton builds and its tests fail; reference solution passes with gcc 13 and clang 18, with and without ASan/UBSan, on Linux x86-64. Not run on hardware."
updated: 2026-12-22
---

# Lab: a PWM planner and a software-timer pool

Time: 2 to 3 hours. Host only: a C compiler and `make`.

You write the two pieces of timer software that are pure logic, so that they can be tested without a board and reused on one.

## Setup

```bash
cd lab
make test        # builds, then fails: every function is a stub
```

Edit only `src/pwmplan.c` and `src/tpool.c`. The headers in `include/` are the contract; read them completely first. Write the arithmetic on paper before writing code.

## Task A: the planner (`include/pwmplan.h`)

1. `pp_timer_clock_hz`: the STM32F446 APB timer clock from HCLK, the APB prescaler and `TIMPRE`. Reject prescalers that do not exist.
2. `pp_plan`: find `PSC` and `ARR` for a frequency given in millihertz, for edge- or center-aligned PWM on a 16- or 32-bit timer, with a minimum number of duty steps.
3. `pp_duty_to_ccr` and `pp_pulse_to_ccr`.

Acceptance criteria:

- The planner returns the **smallest possible frequency error**; among equal errors, the smallest `PSC`. Taking the first prescaler that fits is not sufficient.
- No floating point (the target may have to run this without an FPU, and ties must be exact).
- No intermediate overflow for timer clocks up to 180 MHz and pulses up to 20 s.
- Runs fast enough that the test suite finishes in a few seconds.

## Task B: the timer pool (`include/tpool.h`)

A fixed array of `TP_CAPACITY` timers, no allocation, time read from an injected clock function.

Acceptance criteria:

- One-shot and periodic timers; callbacks run from `tp_poll` in deadline order, ties in start order.
- Correct when the 32-bit tick counter wraps.
- Periodic timers stay on their original time grid. After a stall, the callback runs once and reports how many periods were missed.
- Handles of finished or cancelled timers are rejected, even after the slot has been reused.
- Callbacks may start and cancel any timer, including their own. A timer started during a poll never runs in that same poll.
- `tp_next_due` lets the caller sleep until the next deadline.

## Self-check

```bash
make test
make SAN=1 test
make CC=clang test     # if clang is installed
```

Each failed check prints its file and line. All must pass with no warnings.

Then answer without looking at the code: why can your planner stop searching where it does? Why does your pool need something besides the slot index in a handle?

## Troubleshooting

- *Planner is right on exact cases, wrong on one other:* compare errors on the values the header defines (rounded millihertz), not on `ARR` differences.
- *Planner hangs:* you are looping over `ARR` as well as `PSC`. For a given `PSC` only the neighbours of one `ARR` can be best.
- *Pool passes until the wrap test:* you compare deadlines with `<`. Compare distances from `now`.
- *A callback runs twice in one poll, or forever:* decide which timers are due before running any callback, or mark what was created during this poll.

## Extensions

1. Add a timer-wheel back end behind the same header and compare the work done per poll.
2. **On a real NUCLEO-F446RE (not physically validated here):** use the planner's output to drive PWM on PA5 (TIM2 channel 1, AF1, the on-board LED), ramp the duty through a gamma table, and feed the pool from a 1 kHz SysTick. Verify the frequency with a logic analyzer and record the measured error in ppm.
3. Make `tp_poll` callable from an interrupt while the main loop starts timers. State which critical sections you need and why.

A reference solution is in `solutions/lab/`. Open it after your tests pass, or after a serious attempt.
