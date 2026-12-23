# Solution: the autosampler that files a result under the wrong vial

## Investigation

### 1. Read the log backwards

`sample 7: measured vial 6` arrives 77 ms after the timeout of sample 6. The carousel needs
about 50 ms to travel one vial and then 40 ms of settling, so sample 7's carousel move cannot
have finished honestly. Something reported `MOVE_OK` early.

### 2. Catch the impossible call

`on_settled` is only ever scheduled by `poll_axis`, which stores the timer id in `mv->settle`.
So "`on_settled` runs for a record whose `settle` is `TIMER_NONE`" should be impossible:

```console
$ make gdb-server                       # other terminal
$ gdb-multiarch build/demo.elf
(gdb) target remote :3333
(gdb) break on_settled if ((move_t *)arg)->settle == 0
(gdb) continue
Breakpoint 1, on_settled (arg=0x2000004c <g_records>) at src/motion.c:52
(gdb) p g_now
$1 = 1930
(gdb) p *(move_t *)arg
$2 = {target = 2800, done = 0x8000451 <carousel_done>, ctx = 0x0, deadline = 4352, settle = 0, axis = 0}
(gdb) p g_position
$3 = {2400, 0}
(gdb) bt
#0  on_settled (arg=0x2000004c <g_records>) at src/motion.c:52
#1  0x080008fc in timer_tick () at src/soft_timer.c:87
#2  0x080005e6 in main () at src/demo.c:125
```

(The output above was captured with QEMU listening on a different port.) It is possible after
all. The record describes sample 7's move (target 2800), the carousel is still at vial 6
(2400), and tick 1930 is the tick of sample 6's timeout. `g_records` starts at `0x2000004c`
(also in `build/demo.map`), so this is the first block of the pool: the one that sample 6's
move used.

### 3. Look at the whole tick

```console
(gdb) break soft_timer.c:87 if n > 1
(gdb) continue
Breakpoint 1, timer_tick () at src/soft_timer.c:87
87	        due[k].fn(due[k].arg);
(gdb) p g_now
$1 = 1930
(gdb) p k
$2 = 0
(gdb) p n
$3 = 2
(gdb) p due[0]
$4 = {fn = 0x80006d5 <on_deadline>, arg = 0x2000004c <g_records>}
(gdb) p due[1]
$5 = {fn = 0x80006df <on_settled>, arg = 0x2000004c <g_records>}
(gdb) p *(move_t *)due[0].arg
$6 = {target = 2400, done = 0x8000451 <carousel_done>, ctx = 0x0, deadline = 4096, settle = 4097, axis = 0}
(gdb) p g_timer[0]
$7 = {fn = 0x80006d5 <on_deadline>, ..., remaining = 0, generation = 17, active = false}
(gdb) p g_timer[1]
$8 = {fn = 0x80006df <on_settled>, ..., remaining = 0, generation = 17, active = false}
```

The deadline and the settle timer of the same move expire on the same tick, and both are
already in `due[]` before either runs.

## Root cause

1. Tick 1930: both timers are copied into `due[]` and released.
2. `on_deadline` runs `finish()`: it calls `timer_stop(mv->settle)`, which finds the timer
   inactive and does nothing, frees the record and reports `MOVE_TIMEOUT`.
3. The application starts the next move from the callback. The pool is last-in first-out, so it
   hands out the same block.
4. `timer_tick` continues with `due[1]`: `on_settled(arg)`, whose `arg` now names the new move.
   It reports `MOVE_OK`, stops the new move's deadline and the motor. The application lowers
   the probe into the vial that is still there.

This is a use after free: a pointer to a record kept (in `due[]`) beyond the record's
lifetime. No allocator can flag it here, because by the time it is used the block is validly
allocated again. The snapshot in `timer_tick` breaks the promise in `soft_timer.h`, "Stop a
timer: its callback will not be called". `motion.c` relies on that promise and is otherwise
correct.

It is rare because the arrival must put the last settling tick exactly on the deadline tick:
one tick in 600.

With no follow-up move the same stale call runs on a freed record filled with `0xA5`: a motor
command for axis 2779096485, then a write through that index. The test
`test_late_arrival` ends in `Default_Handler` for this reason.

## Fix

`solution/src/soft_timer.c`: first count all timers down, then walk the table and, for each
timer that is still active with nothing remaining, release it and call it immediately. A timer
stays stoppable until the moment its own callback starts. Timers started by callbacks have at
least one tick remaining, so they are not run early. No snapshot, no extra storage.

## Alternative fixes

* Keep `due[]` but store the timer id, and before each call check that nobody stopped it. This
  needs a third timer state (expired but not yet run), because at present the timer is released
  during collection.
* Defend in `motion.c`: give callbacks a move number instead of a pointer
  (`index | generation << 8`) and ignore numbers that are no longer current. It repairs this
  module; the timer service still breaks its contract for the next user.
* Allocating the pool first-in first-out, or delaying reuse by a tick, only changes which wrong
  thing happens.
* Making the deadline one tick longer is not a fix: some other arrival time collides.

## Prevention

* Rule for any event or timer dispatcher: cancellation must be honoured for events that are due
  but not yet delivered. State that in the header and test it: two timers on one tick, the first
  stops the second.
* Sweep timing tests across a boundary tick by tick instead of testing "early" and "late".
* Pass generation-checked handles, not pointers, to anything that calls you back later.
* Poisoning freed pool blocks caught one variant; also assert in callbacks that the object is in
  the state that scheduled them (`settle != TIMER_NONE` in `on_settled`).
* Review question: "between the decision to call this and the call, what else can run?"
