# Solution — The data logger that stops recording

Tool output below was captured on Linux x86-64 (gcc 13.3, glibc 2.39, gdb 15.1) from the
unmodified challenge. Addresses, thread ids and record counts differ on every run.

## 1. Investigation

### Reproduce and look at every thread

```console
$ build/logger &
logger: 3 samplers, one record each per 2 ms, status every 250 ms
[ 250 ms] records=360   blocks=22   dropped=0
[ 500 ms] records=721   blocks=45   dropped=0
storage: write of block 60 failed (card busy) - block kept for retry
sampler soil    : record 320 refused (storage error)
$ gdb -q -p $(pgrep -x logger)
(gdb) info threads
  Id   Target Id                                 Frame
* 1    Thread 0x7f67e7e90740 (LWP 1929) "logger" futex_wait (private=0, expected=2, futex_word=0x55abcbdce080 <log>) at ../sysdeps/nptl/futex-internal.h:146
  2    Thread 0x7f67e6bfd6c0 (LWP 1933) "logger" futex_wait (private=0, expected=2, futex_word=0x55abcbdce080 <log>) at ../sysdeps/nptl/futex-internal.h:146
  3    Thread 0x7f67e73fe6c0 (LWP 1932) "logger" futex_wait (private=0, expected=2, futex_word=0x55abcbdce080 <log>) at ../sysdeps/nptl/futex-internal.h:146
  4    Thread 0x7f67e7bff6c0 (LWP 1931) "logger" futex_wait (private=0, expected=2, futex_word=0x55abcbdce080 <log>) at ../sysdeps/nptl/futex-internal.h:146
```

Four threads, all asleep in the kernel on the *same* futex word, and that word is the
address of `log` - i.e. of `log.lock`, the first member of `reclog_t`.

`thread apply all bt 6` (library frames #0-#3 are identical in every thread and are shown
once):

```console
Thread 4 (Thread 0x7f67e7bff6c0 (LWP 1931) "logger"):
#0  futex_wait (private=0, expected=2, futex_word=0x55abcbdce080 <log>) at ../sysdeps/nptl/futex-internal.h:146
#1  __GI___lll_lock_wait (futex=futex@entry=0x55abcbdce080 <log>, private=0) at ./nptl/lowlevellock.c:49
#2  0x00007f67e7c9fed1 in lll_mutex_lock_optimized (mutex=0x55abcbdce080 <log>) at ./nptl/pthread_mutex_lock.c:48
#3  ___pthread_mutex_lock (mutex=mutex@entry=0x55abcbdce080 <log>) at ./nptl/pthread_mutex_lock.c:93
#4  0x000055abcbdcb850 in reclog_append (log=0x55abcbdce080 <log>, sensor=1 '\001', ts_ms=4298436, payload=payload@entry=0x7f67e7bfee80, len=len@entry=8) at src/reclog.c:77
#5  0x000055abcbdcb3f7 in sampler_main (arg=0x7ffd4308db60) at src/main.c:60
Thread 3 (Thread 0x7f67e73fe6c0 (LWP 1932) "logger"):
#4  0x000055abcbdcb850 in reclog_append (log=0x55abcbdce080 <log>, sensor=2 '\002', ts_ms=4298436, payload=payload@entry=0x7f67e73fde80, len=len@entry=8) at src/reclog.c:77
#5  0x000055abcbdcb3f7 in sampler_main (arg=0x7ffd4308db80) at src/main.c:60
Thread 2 (Thread 0x7f67e6bfd6c0 (LWP 1933) "logger"):
#4  0x000055abcbdcb850 in reclog_append (log=0x55abcbdce080 <log>, sensor=3 '\003', ts_ms=4298437, payload=payload@entry=0x7f67e6bfce80, len=len@entry=8) at src/reclog.c:77
#5  0x000055abcbdcb3f7 in sampler_main (arg=0x7ffd4308dba0) at src/main.c:60
Thread 1 (Thread 0x7f67e7e90740 (LWP 1929) "logger"):
#4  0x000055abcbdcb9b7 in reclog_get_stats (log=log@entry=0x55abcbdce080 <log>, out=out@entry=0x7ffd4308db20) at src/reclog.c:128
#5  0x000055abcbdcb5db in main (argc=<optimized out>, argv=<optimized out>) at src/main.c:106
```

Every thread is inside `pthread_mutex_lock(&log->lock)`: the three samplers at
`reclog.c:77` (the lock at the top of `reclog_append`), the main thread at `reclog.c:128`
(`reclog_get_stats`). That explains the frozen status display: it needs the same lock.

### Who holds the lock?

glibc stores the kernel thread id of the holder in the mutex:

```console
(gdb) thread 1
(gdb) frame 4
#4  0x000055abcbdcb9b7 in reclog_get_stats (log=log@entry=0x55abcbdce080 <log>, out=out@entry=0x7ffd4308db20) at src/reclog.c:128
128	    pthread_mutex_lock(&log->lock);
(gdb) print log->lock.__data.__owner
$1 = 1933
(gdb) print log->stats
$2 = {appended = 960, dropped = 1, blocks_written = 59, records_written = 944, sink_errors = 1}
(gdb) print log->used
$3 = 256
```

The owner is LWP 1933. That is thread 2 - the soil sampler (`sensor=3`), the one whose
"record refused" line was the last thing printed. And thread 2 is itself *waiting* for the
lock, with exactly one `reclog_append` frame on its stack. A thread that owns a
non-recursive mutex and blocks in `pthread_mutex_lock` on it can never be woken: the only
thread allowed to unlock is the one that is asleep.

Because there is only one `reclog_append` frame, the lock was not taken twice by nested
calls. It was taken by an *earlier* `reclog_append` call of the soil sampler, and that call
returned without releasing it. The counters say which call: `dropped = 1`,
`sink_errors = 1`, `used = 256` (the block is full and was kept). It was the call that
returned `RECLOG_E_IO`.

### Read the one path that matters

`src/reclog.c`, lines 77-91:

```c
    pthread_mutex_lock(&log->lock);

    if (log->closed) {
        pthread_mutex_unlock(&log->lock);
        return RECLOG_E_CLOSED;
    }

    if (log->used + total > RECLOG_BLOCK_SIZE) {
        /* No room: the block has to go to storage before this record can be taken. */
        const int rc = flush_locked(log);
        if (rc != RECLOG_OK) {
            log->stats.dropped++;
            return rc;                      /* <-- leaves with the mutex still locked */
        }
    }
```

There are three ways out of the function after the lock is taken. Two of them unlock. The
third, the one taken only when the sink refuses a block, does not.

## 2. Root cause

`reclog_append()` returns on the storage-error path without calling
`pthread_mutex_unlock()`.

The rule involved: a POSIX mutex is not tied to a scope. C has no destructors, so nothing
releases a lock when a function returns; *every* path out of the function must do it
explicitly. A default (`PTHREAD_MUTEX_DEFAULT`) mutex has no owner check and no recursion
count either. POSIX says relocking it from the owning thread is undefined behaviour; on
glibc the practical result is that the caller sleeps forever, as the session above shows
(macOS is documented to behave the same way for its default mutex type; not run here).

So the sequence in the field is:

1. The card reports "busy" on one block write. `flush_locked()` returns `RECLOG_E_IO`.
2. The sampler that happened to trigger that flush gets `RECLOG_E_IO` back - and leaves
   `log->lock` locked.
3. Two milliseconds later the same sampler calls `reclog_append()` again and blocks on
   the lock it still owns. The other two samplers and the status thread queue up behind it.
4. No thread is left that could unlock. The process is alive, idle, and silent.

It took days to show up because it needs a storage error at the exact moment a block is
full, and "card busy" is rare. The earlier "card busy" messages that seemed harmless were
most likely reported by a different code path (`reclog_flush` and `reclog_close` unlock
correctly); that part is an inference, the ticket does not say.

## 3. The fix

`solution/src/reclog.c` adds the missing unlock:

```c
        if (rc != RECLOG_OK) {
            log->stats.dropped++;
            pthread_mutex_unlock(&log->lock);
            return rc;
        }
```

Why it is correct: the lock is now released on all three exits, `stats.dropped` is still
updated while the lock is held, and the kept block is offered to the sink again by the
next append that needs room - which is what the header documents. After the fix:

```console
$ make test
build/test_reclog
[ RUN  ] records come back out of the sink unchanged
[ DONE ] records come back out of the sink unchanged
[ RUN  ] the log keeps working after the sink refused one block
[ DONE ] the log keeps working after the sink refused one block
[ RUN  ] four samplers and a sink that refuses every 7th block
[ DONE ] four samplers and a sink that refuses every 7th block

PASS: all checks passed
$ build/logger | tail -n 2
[3000 ms] records=4231  blocks=264  dropped=1
logger: stopped cleanly - 4231 records accepted, 4231 written in 265 blocks, 1 dropped
```

## 4. Alternative fixes

* **Single exit.** Keep one `pthread_mutex_unlock()` at the bottom and reach it with
  `goto out;` from every error path, carrying the result in a local `rc`. This is the
  idiom the Linux kernel uses for exactly this reason: one unlock cannot be forgotten on
  one of several paths.
* **Lock in a wrapper.** Rename the body to `append_locked()` (it never touches the mutex)
  and make `reclog_append()` three lines: lock, call, unlock. Early returns inside the
  body are then harmless.
* **An error-checking mutex** (`PTHREAD_MUTEX_ERRORCHECK`) is *not* a fix, but a useful
  diagnostic: the second `pthread_mutex_lock()` by the owner would return `EDEADLK` instead
  of sleeping. Only helps if the return value is checked.
* In C++ the lock would be a `std::lock_guard`, released by the destructor on every path
  (RAII) - the reason this class of bug is rarer there.

## 5. Prevention

* **Coding rule:** a function that takes a lock has exactly one place that releases it
  (single-exit or lock-wrapper pattern above). Review question for every early `return`:
  "what is held here?"
* **Test the error paths.** The defect sat on a path no test executed. A fake sink that
  fails on demand (see `tests/test_reclog.c`) makes it a two-second unit test. Fault
  injection for every error return of a dependency is cheap on the host.
* **Watchdog in every concurrency test.** A test that can hang must turn the hang into a
  failure by itself (`alarm()`, or a waiter with a timeout as used here).
* **Static analysis:** clang's `-Wthread-safety` reports "mutex is still held at the end of
  function" at compile time, but only for lock types and functions annotated with its
  capability attributes; plain `pthread_mutex_t` in C is not annotated on Linux, so this
  needs thin annotated wrappers. Not run for this write-up. Whether `gcc -fanalyzer` or
  clang-tidy flag this particular function was not checked either.
* **Dynamic:** on glibc, running the tests with the mutex initialised as
  `PTHREAD_MUTEX_ERRORCHECK` in debug builds, with asserts on the return value of every
  lock call, turns "sleeps forever" into an immediate assertion with a stack trace.
