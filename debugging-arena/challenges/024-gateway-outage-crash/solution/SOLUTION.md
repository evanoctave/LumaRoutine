# Solution: the gateway that crashes a while after the link drops

## Investigation

### 1. Where it dies

With a `-O0 -g` build (`make clean && make CFLAGS="-O0 -g"`):

```console
$ gdb ./build/gwsim
(gdb) run > /dev/null
Program received signal SIGSEGV, Segmentation fault.
0x00005555555553c3 in write_record (...) at src/gwsim.c:34
34	    disk->bytes += m->len;
#1  drain (q=0x7ffff7fb97a8, ...) at src/gateway.c:74
#2  gw_flush_historian (...) at src/gateway.c:83
#3  main () at src/gwsim.c:72
(gdb) frame 1
(gdb) p *m
$1 = {refs = 0, seq = 81, t_ms = 40000, node = 1, kind = 0 '\000', len = 9 '\t', ...}
```

(The debug heap keeps the pages reserved but unreadable to the program; gdb can still show
them.) `refs = 0` while the historian queue still lists the message: somebody gave up a
reference that was not theirs. Message #81 was received at t = 40 s, the moment the link died,
so it is the first one that is never acknowledged.

`make SAN=1 run` reaches the same point and names the release that took the count to zero:
`msg_unref` from `on_timeout`, `src/uplink.c:24`. That is where the last reference went, which
is not necessarily the wrong one. All releases look reasonable one at a time, so log them all.

### 2. The life of message 81

```console
(gdb) break msg_ref if m->seq == 81
(gdb) commands            # silent; print refs; bt 3; continue
(gdb) break msg_unref if m != 0 && m->seq == 81
(gdb) commands            # the same
(gdb) run > /dev/null
== msg_ref    refs before=1
#1  msgq_push (q=0x7ffff7fb97a8, ...) at src/msgq.c:25
#2  gw_ingest (..., now_ms=40000, ...) at src/gateway.c:50            historian
== msg_ref    refs before=2
#1  msgq_push (q=0x7ffff7fb9350, ...) at src/msgq.c:25
#2  uplink_submit (...) at src/uplink.c:15                            uplink backlog
== msg_unref  refs before=3
#1  gw_ingest (...) at src/gateway.c:55                               creator lets go
== msg_unref  refs before=2
#1  discard (q=0x7ffff7fb9350, ...) at src/msgq.c:8
#2  msgq_unpop (q=0x7ffff7fb9350, ...) at src/msgq.c:45               uplink lets go
== msg_unref  refs before=1
#1  on_timeout (u=0x7ffff7fb9350) at src/uplink.c:24
#2  uplink_tick (..., now_ms=50000) at src/uplink.c:33                uplink lets go AGAIN
Program received signal SIGSEGV, Segmentation fault.
0x00005555555553c3 in write_record (...) at src/gwsim.c:34
```

(The notes in the right margin were added by hand.) Two owners after ingest: the historian and
the uplink. The uplink releases twice: once
inside `msgq_unpop`, once more in its caller.

## Root cause

`msgq_unpop` receives the caller's reference. Its two outcomes both dispose of it: queued again,
or, when the backlog is full, passed to `discard()`, which releases it. `on_timeout` assumed
that a `false` return left the reference with the caller:

```c
if (!msgq_unpop(&u->backlog, u->inflight)) {
    u->displaced++;
    msg_unref(u->inflight);             /* second release of the same reference */
}
```

The second release takes the historian's reference. The block is freed while its pointer is
still in the historian queue, and the next flush reads freed memory (C11 6.2.4: using an object
after its lifetime has ended is undefined behaviour).

Why it needs a long outage: `msgq_unpop` fails only if the backlog is full, which takes at
least `backlog` new messages during one 5 s ack wait or across several waits. A short blip
retries successfully. And it needs the historian not to have flushed yet; if it had, the same
bug would show as an access to a freed block inside `on_timeout`.

## Fix

Delete the caller's `msg_unref` and state in `msgq.h` that the reference is consumed in both
cases (`solution/`). The counters stay as before: the queue counts the drop.

## Alternative fixes

* The opposite contract: on `false`, `msgq_unpop` touches nothing and the caller releases. Then
  `msgq_unpop` must still count the drop, or `uplink_dropped` loses messages. Either contract is
  fine; having half of each is not.
* Make the function `void`. A result that nobody has to act on cannot be acted on wrongly; the
  `displaced` statistic moves into the queue.
* Taking an extra `msg_ref` before the call would also balance the count, but hides the rule.

## Prevention

* Coding rule: every function that accepts a reference-counted pointer documents whether it
  borrows, takes its own, or consumes, for every return path. Name consuming functions so
  (`..._take`, `..._consume`).
* Review question for each `unref`: "which reference is this, and where was it acquired?"
* Test failure branches, not only the happy path: a test with the link down and more messages
  than the backlog reaches this line.
* Keep the debug heap (or ASan) in the test build, and assert that the live block count returns
  to zero, so that both an extra release and a missing one fail.
* Do not expect static analysis to find this one: the release is behind a reference count and a
  function boundary (no analyzer was run for this write-up).
