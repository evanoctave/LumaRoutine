# Solution: dbg-020, the second batch

All output below was captured with arm-none-eabi-gcc 13.2, QEMU 8.2 and gdb-multiarch on
Linux. Addresses depend on the compiler; the method does not.

## Investigation

**1. Narrow the symptom.** Stage 2 of batch 2 reports set point 251.0 C, recipe 120.0 C.
`active` in `cure_run()` is a private stack copy whose address never leaves the function, so no
code in `cure.c` other than the trim loop writes to it.

**2. Stop in the second batch and look at the copy.** With `make debug` running:

```console
(gdb) break cure_run
(gdb) ignore 1 1
(gdb) continue
(gdb) break *0x8000518           # first instruction after the copy and trim loops
(gdb) continue
(gdb) x/8dw $sp+16
0x2001ff40:     3       4000    900     400
0x2001ff50:     1200    600     1500    800
```

The copy is correct: 1200 (120.0 C) for stage 2 at `0x2001ff50`. It goes wrong afterwards.

**3. Watch that word.**

```console
(gdb) watch *(int *)0x2001ff50
(gdb) continue
Old value = 1200
New value = 1210
ramp_tick (ctx=0x2001ff44) at src/heater.c:28
#0  ramp_tick (ctx=0x2001ff44) at src/heater.c:28
#1  0x08000292 in SysTick_Handler () at src/swtimer.c:102
#2  <signal handler called>
#3  swtimer_sleep_ms (ms=ms@entry=2) at src/swtimer.c:86
#4  0x0800054e in approach (..., target=900) at src/cure.c:46
#5  cure_run (...) at src/cure.c:81
#6  0x08000892 in run_batch (number=number@entry=2) at src/main.c:75
#7  0x08000ba6 in main () at src/main.c:87
(gdb) print *r
$1 = {duty = 4000, target = 900, step = 400, elapsed_ms = 1210, done = 88}
(gdb) print s_ramp_timer
$3 = {next = 0x20000034 <s_uptime_timer>, period_ms = 10, remaining_ms = 10, fn = 0x800029d <ramp_tick>, ctx = 0x2001ff44, active = true}
```

The soft-start ramp timer is still running during the cure cycle. Read `*r` against the memory
dump: `duty`, `target`, `step` are really `approach_limit_ms`, stage 1's target and hold time,
and `elapsed_ms` is stage 2's target. It grows by 10 every 10 ms, that is 1.0 C per 10 ms, from
the moment the copy is made until stage 2 reads it. `done` overlays the low byte of stage 2's
hold time (600 = 0x0258, byte 0x58 = 88), which is non-zero, so the callback returns early and
touches nothing else. That is why the damage is so quiet: one field, no fault, no PWM glitch.

**4. Who left it running.** `ctx` is `0x2001ff44`, a stack address (RAM ends at `0x20020000`;
`.bss` ends at `0x2000004c`, see `build/oven.map`). It is `&ramp` from `heater_soft_start()`.
That function has four ways out after `swtimer_start()`: ramp complete, door open, timeout,
and "chamber already warm". Three stop the timer. The warm one does not.

**Tools that said nothing.** The build uses `-Wall -Wextra -Wpedantic`. An additional compile of
`heater.c` with `-Wdangling-pointer=2 -fanalyzer` also produced no diagnostic: the address
escapes through `swtimer_start()`, defined in another translation unit, and the analysis does
not know the callee keeps it. AddressSanitizer is not available for this target.

## Root cause

`ramp` has automatic storage duration: its lifetime ends when `heater_soft_start()` returns
(C11 6.2.4), and the pointer the timer holds becomes indeterminate. Using it is undefined
behaviour. On this machine "undefined" has a concrete shape: the stack is just RAM that the next
call chain reuses, and `preheat()` and `cure_run()` are both called from `run_batch()`, so their
frames overlap. A periodic interrupt keeps executing `ramp->elapsed_ms += 10` on whatever now
lives at that offset.

A cold start takes the "ramp complete" path, which stops the timer. A hot chamber reaches the
temperature band before the ramp is done and takes the early return.

## Fix

`solution/src/heater.c` turns the three early returns into `break`s so that every path after
`swtimer_start()` leaves through one `swtimer_stop()`.

### Alternative fixes

* Adding `swtimer_stop()` before the warm `return` is enough today; the next added exit path can
  reintroduce the bug.
* Making `ramp` `static` removes the memory corruption but not the defect: the ramp keeps
  driving the element after the function said it was finished. The tests reject it. `static`
  state *plus* stopping the timer is a good design.
* `__attribute__((cleanup))` (GCC/Clang extension) or, in C++, an RAII guard that stops the
  timer in its destructor ties the registration to the scope.

## Prevention

* Coding rule: whatever is registered with something that outlives the caller (timer, DMA,
  interrupt, queue) has either static lifetime, or is deregistered on a single exit path.
* Review question for every `&local` passed to a function: "does the callee keep it after it
  returns, and if so, where is it forgotten again?"
* API design: document the ownership in the header (`swtimer_start` keeps `ctx` until
  `swtimer_stop`), or let the timer object embed its own context.
* Test: after each way a blocking operation can end, fill a stack array, wait a few periods and
  check it is unchanged, as `tests/test_oven.c` does.
* Debug builds can assert in the tick handler that no `ctx` points between the current stack
  pointer region and `_estack` unless the timer was declared as stack-owned.
