# Solution: The black box that loses a trip now and then

Output captured with gcc 13.3.0 and gdb on Linux x86-64 (4 CPUs).

## 1. Investigation

The ring's header says "one producer and one consumer". Ask the debugger who produces:

```console
$ gdb -batch -ex 'break evring_push' -ex run -ex bt -ex continue -ex bt build/drivesim
Thread 2 "drivesim" hit Breakpoint 1, evring_push (...) at src/evring.c:16
#1  append (...) at src/recorder.c:31
#2  rec_sample (...) at src/recorder.c:41
#3  drive_step (...) at src/drive.c:31
#4  control_thread (...) at src/main.c:50
Thread 3 "drivesim" hit Breakpoint 1, evring_push (...) at src/evring.c:16
#1  append (...) at src/recorder.c:31
#2  rec_on_fault (...) at src/recorder.c:48
#3  faults_set (...) at src/faults.c:30
#4  supervisor_poll (...) at src/drive.c:37
#5  supervisor_thread (...) at src/main.c:64
```

Two different threads. ThreadSanitizer says the same from the other side:

```console
$ make TSAN=1 && TSAN_OPTIONS=halt_on_error=1 build/drivesim
WARNING: ThreadSanitizer: data race
  Read of size 8 by thread T2:
    #0 evring_push src/evring.c:26
    #1 append src/recorder.c:31
    #2 rec_on_fault src/recorder.c:48
    #3 faults_set src/faults.c:30
    #4 supervisor_poll src/drive.c:37
  Previous write of size 8 by thread T1:
    #0 evring_push src/evring.c:27
    #1 append src/recorder.c:31
    #2 rec_sample src/recorder.c:41
  Location is global 's_rec'
```

## 2. Root cause

`faults_set` calls its listener after releasing the table lock, on the caller's thread. The
listener pushes into the same ring as the control loop. The mutex in the fault table protects
the table, not the recorder.

With two producers P and Q:

| step | P | Q | effect |
|---|---|---|---|
| 1 | loads `head = h` | loads `head = h` | both own slot `h` |
| 2 | writes `slot[h]` | writes `slot[h]` | one record overwrites the other, or the two structure copies interleave (bad checksum) |
| 3 | stores `head = h + 1` | stores `head = h + 1` | two successful pushes, one record: lost and not counted |

If P is preempted between 1 and 3 while Q pushes many records, P's store moves `head`
**backwards**. The consumer's cached head is then ahead of the real one; `tail` can pass `head`,
and because it compares for equality only, it walks through old slots again (the enormous
"repeated" counts). The release/acquire pairs are correct, but they order one producer against
one consumer; they do not make two producers exclude each other. The single-producer rule is what
lets `head` be loaded relaxed and stored without a read-modify-write.

## 3. The fix

A mutex in the recorder around `evring_push` (see `src/recorder.c`, `include/recorder.h` here).
All pushing threads then behave as one producer, one at a time: the unlock/lock pair also hands
over `tail_cache` and `high_water`. The consumer side does not take the lock, so the control
loop can at worst wait for one record copy by another producer, never for storage.

Verification: `make test` on the broken tree failed 20 of 20 times and passed 20 of 20 with the
fix. The stress run alone is not that dependable: the broken test binary without
ThreadSanitizer passed 1 time in 20 here, which is why `make test` has both passes.

## 4. Alternatives

* **One ring per producer class**, merged by the logger. Note that faults are raised by *two*
  threads (the control loop trips overcurrent), so a "fault ring" is still multi-producer.
  It has to be one ring per thread.
* **A multi-producer ring** that claims slots with `atomic_compare_exchange` and publishes each
  slot with a sequence number. Correct and lock-free, and considerably more code to get right.
* **Post faults to the control thread** through a mailbox and let it do all the recording. Clean,
  but it changes who calls the listener and delays fault records by up to one period.
* On a real drive with a high-priority control loop, use a priority-inheritance mutex
  (`PTHREAD_PRIO_INHERIT`) or the per-thread rings, to bound priority inversion.

## Prevention

* **Coding rule:** a structure with a threading restriction states it in the header, and its
  owner module enforces it. Debug builds can record the first producer's `pthread_self()` and
  assert that every later push matches it.
* **Review question:** "Which thread does this callback run on?" for every registration of a
  function pointer.
* **Test:** drive each public entry point from a different thread under `-fsanitize=thread`.
* **Design:** reusing a proven component re-opens its assumptions; list them at the point of reuse.
