---
id: dbg-033-telemetry-gateway-stalls-under-load
title: "The telemetry gateway that goes quiet under load"
type: challenge
domain: debugging
tags: [c, pthreads, gateway, hang, gdb, tsan]
difficulty: 3
updated: 2026-12-23
---

# The telemetry gateway that goes quiet under load

## Scenario

A gateway sits between a site's field devices and a cloud service. Each device connection
is a *session* (`src/session.c`). Measurement frames go into a bounded queue that a single
transmit thread drains over a slow link (`src/uplink.c`). When a device disconnects, its
unsent frames are thrown away, because the cloud rejects data that arrives after the
"device offline" notice.

Hand-over note from the colleague who is moving to another project:

> Bench tests with one device have been green for weeks. At the pilot site, with a few
> dozen devices on a flaky radio network (lots of reconnects), the gateway goes quiet after
> anything from a minute to a day: no frames leave, new devices are not accepted, the
> process is still there and uses no CPU. systemd does not notice because nothing crashed.
> I wrote a soak build (`src/main.c`) that hammers connect/disconnect from four threads; it
> gets there almost immediately. I added printing to the transport, which made it much
> rarer, and then ran out of time. Each module passed its own unit tests.

## What you observe

```console
$ make run
build/runlimit 9 build/gateway
gateway: soak with 4 device threads for 6 s

[runlimit] 'build/gateway' is still running after 9 s and was killed.
make: *** [Makefile:44: run] Error 124
```

The soak should print a status line every 250 ms and finish after six seconds. It prints
none, or only the first few, and never ends. `runlimit` only gives you your terminal back;
start `build/gateway` directly when you want the process to stay around for inspection.

```console
$ make test
build/test_gateway
[ RUN  ] frames are delivered in order and counted per session
[ DONE ] frames are delivered in order and counted per session
[ RUN  ] a device disconnects while one of its frames is being transmitted
  FAIL: after 3 s, uplink_pump() has not returned and session_close() has not returned.

FAILED: the gateway stops when a disconnect overlaps a transmission
make: *** [Makefile:47: test] Error 1
```

## Your task

1. Explain the stall: which threads are blocked, on what, and who has it. Draw it.
2. Fix it without weakening what the headers in `include/` promise: queued frames of a
   closed session are discarded, a frame already on the wire is counted, and the transport
   is never used by two threads at once.
3. `make test` must pass, and `build/gateway` must run to its last line.

## Rules

* Edit only `src/session.c` and `src/uplink.c`.
* Do not edit the tests, the Makefile, the headers or `src/main.c`.
* Do not open `solution/` until you have a fix that passes, or you have honestly used all
  the hints.

## How to run

```bash
make             # build everything into build/
make run         # the soak (killed after 9 s if it never exits)
make test        # exit status 0 only when the defect is fixed
build/gateway &  # leave it running, then inspect it:  gdb -p <pid>
make TSAN=1      # ThreadSanitizer build (run `make clean` first)
make clean
```

Needs a C11 compiler (`cc`), `make` and POSIX threads. `gdb` (Linux) or `lldb` (macOS).

## What you will practise

* Reading the stacks of every thread of a hung process and turning them into a picture of
  who waits for whom.
* Reasoning about more than one mutex across module boundaries.
* Using a dynamic checker that can report a problem of this family before it bites.
