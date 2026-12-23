# Solution: a lock-order inversion between two modules

## Investigation

The soak stops almost at once. The process is alive, sleeping (`S`), and its CPU time is not
moving, so this is not a busy loop:

```console
$ ps -o pid,stat,pcpu,time,nlwp -p 22924
  PID STAT %CPU     TIME NLWP
22924 Sl    0.0 00:00:00    6
```

Attach and ask every thread where it is. From one hung run (glibc frames #0-#2, which are
the inside of `pthread_mutex_lock`, removed; long argument lists trimmed):

```console
$ gdb -p <pid> -batch -ex 'thread apply all bt' \
      -ex 'p s_lock.__data.__owner' -ex 'p u_lock.__data.__owner'
Thread 6 (Thread 0x7f2b3a1ff6c0 (LWP 24098) "gateway"):
#3  ___pthread_mutex_lock at ./nptl/pthread_mutex_lock.c:93
#4  session_note_delivered (sid=1, seq=1) at src/session.c:83
#5  uplink_pump () at src/uplink.c:68
#6  transmit_main (arg=<optimized out>) at src/main.c:59
Thread 5 (Thread 0x7f2b399fe6c0 (LWP 24099) "gateway"):
#3  ___pthread_mutex_lock at ./nptl/pthread_mutex_lock.c:93
#4  uplink_drop_session (sid=sid@entry=1) at src/uplink.c:84
#5  session_close (sid=sid@entry=1) at src/session.c:73
#6  device_main (arg=<optimized out>) at src/main.c:86
Thread 4 (Thread 0x7f2b391fd6c0 (LWP 24100) "gateway"):
#4  session_close (sid=sid@entry=0) at src/session.c:63
Thread 3 (Thread 0x7f2b389fc6c0 (LWP 24101) "gateway"):
#4  session_open (device_id=device_id@entry=1002) at src/session.c:43
Thread 2 (Thread 0x7f2b381fb6c0 (LWP 24102) "gateway"):
#4  session_close (sid=sid@entry=2) at src/session.c:63
Thread 1 (Thread 0x7f2b3a43f740 (LWP 24096) "gateway"):
#4  uplink_get_stats (out=out@entry=0x7fff1d603f30) at src/uplink.c:109
#5  main (argc=<optimized out>, argv=<optimized out>) at src/main.c:119
$1 = 24099
$2 = 24098
```

`s_lock` is owned by LWP 24099 (thread 5) and `u_lock` by LWP 24098 (thread 6):

```
 thread 6 (transmit)                      thread 5 (a disconnect)
 uplink_pump          holds u_lock        session_close        holds s_lock
   session_note_delivered                   uplink_drop_session
     wants s_lock  ----------------------------> held here
         held here <------------------------------  wants u_lock
```

That is a cycle. Threads 1 to 4 are not part of it; they are queued behind one of the two
locks. That is why "nothing works any more" although only two threads made a mistake.

### The same answer without waiting for a hang

ThreadSanitizer records the order in which each thread takes mutexes and reports a cycle in
that graph. `make clean && make TSAN=1`, then
`TSAN_OPTIONS=halt_on_error=1 build/gateway 2` (head of the report):

```
WARNING: ThreadSanitizer: lock-order-inversion (potential deadlock) (pid=23342)
  Cycle in lock order graph: M0 (0x55eb6ee061e0) => M1 (0x55eb6ee05260) => M0

  Mutex M1 acquired here while holding mutex M0 in thread T1:
    #0 pthread_mutex_lock ...
    #1 session_note_delivered src/session.c:83
    #2 uplink_pump src/uplink.c:68
    #3 transmit_main src/main.c:59
  ...
  Mutex M0 acquired here while holding mutex M1 in thread T2:
    #0 pthread_mutex_lock ...
    #1 uplink_drop_session src/uplink.c:84
```

`valgrind --tool=helgrind` reports the same pair from the other side
(`lock order "0x10C260 before 0x10D1E0" violated`, with `session.c:63` followed by
`uplink.c:84` as the established order and `uplink.c:56` then `session.c:83` as the
violation). Helgrind used a lot of memory on this soak; keep the run to one second.

## Root cause

A thread that blocks in `pthread_mutex_lock` keeps every mutex it already holds. Two mutexes
taken in opposite orders by two threads can therefore end with each thread owning one and
waiting for ever for the other:

| Path | First | Then |
|---|---|---|
| `session_close` -> `uplink_drop_session` | `s_lock` | `u_lock` |
| `uplink_pump` -> `session_note_delivered` | `u_lock` | `s_lock` |

Each module is correct when read alone. The order only exists across the boundary, in calls
that do not look like locking. It needs a disconnect to start while a transmission is in
progress, which one device on a bench almost never does, and which printing in the transport
shifts around.

## The fix

State the order (session table before queue) and remove the one path that breaks it.
`uplink_pump` copies `sid` and `seq` while it holds `u_lock`, unlocks, and only then calls
`session_note_delivered`. Nothing that call needs is protected by `u_lock`: the two values
are private copies and the session module has its own lock. The transport is still called
under `u_lock`, so two pumps still cannot use it together.

One consequence to think about: between the unlock and the call, the session may be closed.
The header already says a frame that was on the wire when its session closed is counted. A
slot could in principle also be reused in that window, and the delivery would then be
counted for the new session. If that matters, give each slot a generation number and carry it
in the frame. The original code has no such window only because it deadlocks instead.

## Alternative fixes

* **Break the other edge.** Make `session_close` call `uplink_drop_session` after unlocking.
  It removes the cycle, but the slot is already marked free: a `session_open` on another
  thread can reuse it and queue frames under the same `sid` before the drop runs, and those
  new frames are thrown away. The tests here do not force that overlap, so passing them is
  not proof that this variant is right. Writing `dropped_on_close` afterwards is also a
  write to a slot you no longer own. It needs a "closing" state or a generation number.
* **One lock for both modules.** Cannot deadlock on itself, but the transport would then
  block `session_open` while it is sending. A slow link would freeze the gateway in a
  softer way.
* **Do not call the transport under a lock at all.** Copy the head frame, unlock, send, lock
  again and remove it. Better for latency, but the queue can be compacted while you are
  unlocked, so the head may no longer be your frame, and you need a second mutex to keep two
  pumps apart.
* **`trylock` and back off.** Works, but turns a design rule into a retry loop that can
  livelock or silently drop the delivery count.

## Prevention

* **Coding rule:** do not call into another module while holding your lock. Copy what you
  need, unlock, then call. When nesting is unavoidable, write the lock order down next to
  both mutex declarations.
* **Review question:** for every call made between `lock` and `unlock`, "what can this call
  lock, and can any path reach here already holding that?"
* **Test:** overlap the two operations on purpose, as `tests/test_gateway.c` does with the
  clock and transport hooks, instead of hoping a soak finds it.
* **Tooling:** run the stress test under `-fsanitize=thread` in CI. It flags the inconsistent
  order even on a run that did not hang. Clang's `-Wthread-safety` with
  `acquired_before`/`acquired_after` annotations can express an order statically, but those
  ordering checks are beta (`-Wthread-safety-beta`) and this code has no annotations.
