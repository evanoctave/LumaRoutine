# Solution — The conveyor drive that freezes on its first fault

Tool output was captured on Linux x86-64 (gcc 13.3, glibc 2.39, gdb 15.1) from the
unmodified challenge. Addresses and thread ids differ from run to run.

## 1. Investigation

### One backtrace per thread

```console
$ build/conveyor &
...
line:   belt0 on  1206 rpm duty  402 belt1 on  1506 rpm duty  502 belt2 on  1803 rpm duty  601
plant:  parcel jams belt 1 at tick 700
safety: OVERCURRENT on axis 1 (5405 mA) - stopping axes 0..1
$ gdb -q -p $(pgrep -x conveyor)
(gdb) info threads
  Id   Target Id                                    Frame
* 1    Thread 0x7f9094519740 (LWP 13745) "conveyor" futex_wait (private=0, expected=2, futex_word=0x558e7fa50120 <s_lock>) at ../sysdeps/nptl/futex-internal.h:146
  2    Thread 0x7f90941ff6c0 (LWP 13747) "conveyor" futex_wait (private=0, expected=2, futex_word=0x558e7fa50120 <s_lock>) at ../sysdeps/nptl/futex-internal.h:146
(gdb) thread apply all bt

Thread 2 (Thread 0x7f90941ff6c0 (LWP 13747) "conveyor"):
#0  futex_wait (private=0, expected=2, futex_word=0x558e7fa50120 <s_lock>) at ../sysdeps/nptl/futex-internal.h:146
#1  __GI___lll_lock_wait (futex=futex@entry=0x558e7fa50120 <s_lock>, private=0) at ./nptl/lowlevellock.c:49
#2  0x00007f909429fed1 in lll_mutex_lock_optimized (mutex=0x558e7fa50120 <s_lock>) at ./nptl/pthread_mutex_lock.c:48
#3  ___pthread_mutex_lock (mutex=mutex@entry=0x558e7fa50120 <s_lock>) at ./nptl/pthread_mutex_lock.c:93
#4  0x0000558e7fa4d812 in drive_enable (axis=axis@entry=0, on=on@entry=false) at src/drive.c:97
#5  0x0000558e7fa4db5e in on_drive_event (ctx=<optimized out>, axis=1, ev=<optimized out>, st=<optimized out>) at src/safety.c:29
#6  0x0000558e7fa4d6f1 in notify_listeners (axis=axis@entry=1, ev=ev@entry=DRIVE_EV_OVERCURRENT) at src/drive.c:60
#7  0x0000558e7fa4d9f4 in drive_feedback (axis=axis@entry=1, actual_rpm=1241, current_ma=5405) at src/drive.c:152
#8  0x0000558e7fa4d323 in control_main (arg=<optimized out>) at src/main.c:59
#9  0x00007f909429c874 in start_thread (arg=<optimized out>) at ./nptl/pthread_create.c:447
#10 0x00007f9094329b0c in clone3 () at ../sysdeps/unix/sysv/linux/x86_64/clone3.S:78

Thread 1 (Thread 0x7f9094519740 (LWP 13745) "conveyor"):
#0  futex_wait (private=0, expected=2, futex_word=0x558e7fa50120 <s_lock>) at ../sysdeps/nptl/futex-internal.h:146
#1  __GI___lll_lock_wait (futex=futex@entry=0x558e7fa50120 <s_lock>, private=0) at ./nptl/lowlevellock.c:49
#2  0x00007f909429fed1 in lll_mutex_lock_optimized (mutex=0x558e7fa50120 <s_lock>) at ./nptl/pthread_mutex_lock.c:48
#3  ___pthread_mutex_lock (mutex=mutex@entry=0x558e7fa50120 <s_lock>) at ./nptl/pthread_mutex_lock.c:93
#4  0x0000558e7fa4dac7 in drive_get_status (axis=axis@entry=0, out=out@entry=0x7ffc55499280) at src/drive.c:173
#5  0x0000558e7fa4d5b6 in main (argc=<optimized out>, argv=<optimized out>) at src/main.c:95
```

Both threads wait for `s_lock`. Thread 1 (status display) is a plain victim. Thread 2 is
the control thread, and its stack is the whole story when read from the bottom:

| frame | where | lock state |
|---|---|---|
| #7 | `drive_feedback` at `drive.c:152` | took `s_lock` at line 129, still holds it |
| #6 | `notify_listeners` | called with `s_lock` held |
| #5 | `on_drive_event` in `safety.c` | foreign code, running under `s_lock` without knowing it |
| #4 | `drive_enable` at `drive.c:97` | asks for `s_lock` |

### Confirm with the mutex itself

```console
(gdb) print s_lock.__data.__owner
$1 = 13747
(gdb) print s_lock.__data.__kind
$2 = 0
(gdb) print s_axis[1]
$3 = {enabled = true, target_rpm = 1500, actual_rpm = 1241, current_ma = 5405, duty = 567, faults = 1, over_samples = 3, fault_latched = true, at_speed_reported = true}
```

The owner is LWP 13747: thread 2, the very thread that is waiting. `__kind = 0` is
`PTHREAD_MUTEX_TIMED_NP`, glibc's default, non-recursive type. And `s_axis[1]` shows what
that meant on the line: fault detected (`faults = 1`), axis still `enabled`, duty stuck at
567 permille into a stalled motor. Nothing will ever update it again.

Note the loop in `safety.c:29` starts with `a = 0`: the stack shows `drive_enable(axis=0)`.
Not even the first belt was switched off.

## 2. Root cause

`drive_feedback()` calls the listeners while it holds `s_lock`
(`notify_listeners()` at `drive.c:152` and `:161`). A listener that does what `drive.h`
tells it to do - react through the API - calls `drive_enable()`, which locks `s_lock`
again in the same thread.

A default POSIX mutex is not recursive. It has one bit of state that matters here: locked
or not. `pthread_mutex_lock()` on a locked mutex sleeps until the mutex is unlocked, no
matter who locked it. The only thread that could unlock is the one that has just gone to
sleep, so this is a deadlock with a single participant (a *self-deadlock*). POSIX calls the
relock of a `PTHREAD_MUTEX_DEFAULT` mutex undefined behaviour and guarantees the deadlock
for `PTHREAD_MUTEX_NORMAL`; glibc sleeps in both cases, as seen above.

Why three weeks of dry runs did not show it: the only listener action on `AT_SPEED` is a
`printf`. The first API call from inside a listener happened on the first real fault. The
existing unit test covered the speed loop and had no listener that calls back.

The general rule that was broken: **never call code you do not control while holding a
lock.** The callback can take any time, can block, and can call back into you - you have
no way of knowing.

## 3. The fix

`solution/src/drive.c`: `drive_feedback()` only *records* the events while it holds the
lock, copies what the listeners need (the status of the axis and the listener table),
unlocks, and then calls the listeners:

```c
    /* Copy what the listeners need while the state is still consistent. */
    fill_status(a, &snapshot);
    listener_count = s_listener_count;
    memcpy(listeners, s_listeners, sizeof listeners);

    pthread_mutex_unlock(&s_lock);

    notify_listeners(axis, events, event_count, &snapshot, listeners, listener_count);
    return DRIVE_OK;
```

Why this is correct:

* No lock is held while foreign code runs, so a listener may call any `drive_*` function,
  may be slow, and other threads (the status display) are not held up by it.
* The listener still runs synchronously in the thread that called `drive_feedback()` and
  before it returns, as the header promises.
* The `st` pointer a listener receives is a snapshot taken under the lock - consistent, and
  valid during the call, exactly what the header says.
* The fault is latched (`fault_latched`) before the unlock, so a second control thread
  cannot report the same fault twice.

After the fix:

```console
$ make run
...
plant:  parcel jams belt 1 at tick 700
safety: OVERCURRENT on axis 1 (5405 mA) - stopping axes 0..1
safety: axes 0..1 stopped
line:   belt0 OFF  633 rpm duty    0 belt1 OFF  651 rpm duty    0 belt2 on  1803 rpm duty  601
line:   belt0 OFF    0 rpm duty    0 belt1 OFF    0 rpm duty    0 belt2 on  1803 rpm duty  601
...
conveyor: run complete, 1 interlock trip(s), belt 2 still running
```

`make test` prints `PASS: all checks passed`.

A consequence to be aware of: because the lock is dropped, the state of the axis may have
changed again by the time a listener runs (another thread may have re-enabled it). That is
why the listener gets a snapshot and why listeners must treat events as "this happened",
not "this is still true".

## 4. Alternative fixes

* **Recursive mutex** (`PTHREAD_MUTEX_RECURSIVE`). Tried: with `s_lock` created recursive
  and nothing else changed, `make test` passes. It removes the hang, but the listener then
  modifies `s_axis[]` in the middle of `drive_feedback()`, which continues afterwards with
  assumptions made before the call (here: it goes on to the at-speed check for an axis that
  has just been disabled). Every function that calls out now has to be written as if any
  state may change under it. It also keeps all other threads blocked for as long as the
  slowest listener runs. Acceptable as a stop-gap, a poor design.
* **Deferred reaction in the listener.** `safety.c` could set a flag and let another
  thread call `drive_enable()`. That makes the *interlock* work but leaves the trap in
  `drive.c` for the next listener author, contradicts the header - and adds latency to a
  safety action. The tests reject it for that reason (they bring their own listeners).
* **Event queue.** `drive_feedback()` pushes events into a queue; a dispatcher thread
  delivers them. Decouples completely, at the price of asynchronous delivery; the header
  would have to change ("before drive_feedback() returns" no longer holds).
* **Internal `_locked` variants** (`enable_locked()`) do not help here: the listener is
  outside the module and can only use the public API.

## 5. Prevention

* **Coding rule:** no callbacks, no virtual calls, no blocking I/O under a lock. Collect
  under the lock, act after the unlock. In review, for every call through a function
  pointer ask "what is held right now?"
* **Document the locking contract of callbacks** in the header ("called with no drive lock
  held; may call any drive_* function") and test exactly that sentence: a unit test whose
  listener calls every public function. This challenge's tests 2 and 3 are that test; it
  takes milliseconds.
* **Hang-proof tests:** any test that could block runs the risky call in a helper thread
  and waits with a timeout (see `call_bounded()` in the test), plus a global `alarm()`.
* **Debug-build check:** create the mutex as `PTHREAD_MUTEX_ERRORCHECK` in debug builds and
  assert that `pthread_mutex_lock()` returns 0. The relock then returns `EDEADLK` at the
  guilty line instead of sleeping. (Described, not run here.)
* **Tools:** ThreadSanitizer reports lock-order cycles between *different* mutexes; whether
  it flags this single-mutex relock before the process hangs was not tried for this
  write-up, so do not rely on it for this bug class.
