---
id: dbg-032-conveyor-drive-freezes-on-fault-readme
title: "The conveyor drive that freezes on its first fault"
type: challenge
domain: debugging
tags: [c, pthreads, motor-control, callbacks, hang, gdb]
difficulty: 2
updated: 2026-12-23
---

# The conveyor drive that freezes on its first fault

## Scenario

A parcel-sorting line has three belts in a row; belt 0 feeds belt 1, belt 1 feeds belt 2.
The line controller is a Linux process. `src/drive.c` holds the speed loop and the fault
supervision for the three belt motors. Other modules register *listeners* with it and are
told about events. One of them is the interlock in `src/safety.c`: when a motor trips on
over-current (a jammed parcel), it must switch off that belt and every belt upstream of it.

Hand-over note from the commissioning engineer:

> The line ran for three weeks of dry runs without a single problem - speed regulation is
> fine, the "at speed" messages come as expected. Yesterday we had the first real jam, on
> belt 1. The controller printed the over-current message and then did nothing at all any
> more. The panel froze. Belt 1 was **not** switched off: the motor sat stalled at more
> than half duty until the breaker tripped about four seconds later. Belt 0 kept pushing
> parcels onto it.
>
> The process was still there afterwards, 0 % CPU. I restarted it and the line ran again.
>
> I can reproduce it on my laptop with the motor simulation: `conveyor N` jams belt 1 at
> control tick N. It freezes every time, on the first fault. Without a jam (`conveyor 0`)
> it runs to the end. The interlock code looks trivially correct to me, and the unit test
> we had for the drive (speed loop only) passes.

## What you observe

```console
$ make run
build/runlimit 6 build/conveyor
safety: axis 2 at speed (1811 rpm)
safety: axis 0 at speed (1193 rpm)
safety: axis 1 at speed (1528 rpm)
line:   belt0 on  1206 rpm duty  403 belt1 on  1507 rpm duty  504 belt2 on  1807 rpm duty  604
line:   belt0 on  1206 rpm duty  402 belt1 on  1506 rpm duty  502 belt2 on  1803 rpm duty  601
line:   belt0 on  1206 rpm duty  402 belt1 on  1506 rpm duty  502 belt2 on  1803 rpm duty  601
line:   belt0 on  1206 rpm duty  402 belt1 on  1506 rpm duty  502 belt2 on  1803 rpm duty  601
plant:  parcel jams belt 1 at tick 700
safety: OVERCURRENT on axis 1 (5405 mA) - stopping axes 0..1

[runlimit] 'build/conveyor' is still running after 6 s and was killed.
make: *** [Makefile:44: run] Error 124
```

Expected instead: a line `safety: axes 0..1 stopped`, status lines that show belt 0 and
belt 1 `OFF` with duty 0 while belt 2 keeps running, and after two seconds
`conveyor: run complete, 1 interlock trip(s), belt 2 still running`.

`runlimit` only makes sure `make run` returns; start `build/conveyor` yourself when you want
the stuck process to stay around.

```console
$ make test
build/test_drive
[ RUN  ] speed loop reaches the target and reports it once
[ DONE ] speed loop reaches the target and reports it once
[ RUN  ] a listener switches the axis off when it is told about an over-current
  FAIL: drive_feedback() with a persistent over-current has not returned after 2 s.

FAILED: the control thread is stuck
make: *** [Makefile:47: test] Error 1
```

## Your task

1. Find the exact reason the controller stops. Be able to name the thread that is
   responsible, what it is waiting for, and who would have to act for it to continue.
2. Repair it. `include/drive.h` is the contract: what it says about listeners is how the
   module is meant to be used, by the interlock and by the three other teams that are
   writing listeners right now. The contract does not change.
3. `make test` must pass, and `make run` must show the interlock doing its job.

## Rules

* You may edit `src/drive.c` and `src/safety.c`.
* Do not edit the headers, `src/main.c`, the tests or the Makefile.
* Do not open `solution/` before you have a passing fix or have used all the hints.

## How to run

```bash
make              # build everything into build/
make run          # the jam scenario (killed after 6 s if it never finishes)
make test         # exit status 0 only when the defect is fixed
build/conveyor &  # leave it running, then:  gdb -p <pid>
build/conveyor 0  # no jam
make clean
```

Needs a C11 compiler (`cc`), `make`, POSIX threads; `gdb` or `lldb` for the investigation.

## What you will practise

* Reading a multi-thread backtrace of a stuck process and telling the *cause* thread from
  the *victim* threads.
* Reasoning about which locks are held at the moment foreign code (a callback) runs.
* Judging several possible repairs of the same hang by what each one costs later.
