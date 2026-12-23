---
id: assess-fwd-01-solution
title: "Firmware design 1 model answer"
type: doc
domain: embedded
tags: [assessment, solutions]
status: draft
updated: 2026-12-23
---

# Firmware design 1 model answer (spoilers)

## Purpose

One defensible design, with the alternatives. A different design that meets the requirements and
argues for itself scores the same.

## What is here

| File | Content |
|---|---|
| `README.md` | Analysis, state machine, errors, tests, alternatives |
| `xv4.h` | Interface |

## How to use it

Score your own answer first, then compare section by section.

## Prerequisites

A finished attempt.

## How it connects to the rest of Engineering OS

Keep your answer and this one side by side; redo the assessment after at least three months.

## Status

`xv4.h` passes `gcc -std=c11 -Wall -Wextra -Werror -fsyntax-only`. Nothing is implemented or
simulated, so the design is unproven.

## Assumptions

`STATUS` and `FIFO_COUNT` can be read in one transaction (auto-increment). A CRC failure
discards only that sample and the FIFO still advances. The application reads at least every
20 ms.

## Timing and buffering

- 4 x 1000 = 4000 samples/s, one every 250 µs; 32 samples fill in **8 ms**.
- Watermark 16: interrupt after 4 ms, **4 ms left** to start draining.
- A drain reads `STATUS`+`FIFO_COUNT` (3 bytes, 6 µs at 4 MHz), then the burst: 1 + 16 x 3 = 49
  bytes = **98 µs**. About 250 drains/s, near **2.6 %** of the bus per chip, 5.2 % for two.
- Ring of 256 samples: 64 ms, over three times the assumed application latency.
- Timestamps: record `now_us` when the status read starts. With `n` samples waiting, sample `i`
  (0 oldest) of one channel set is about `t - ((n - 1 - i) / 4) x 1000 µs`. The error is under
  one sample period plus service jitter, inside 2 ms. Stamping at parse time would not be.

## State machine

| State | Event | Action | Next |
|---|---|---|---|
| STOPPED | `xv4_start` | write `SRST`; deadline +2.5 ms | RESET_WAIT |
| RESET_WAIT | deadline passed | read `ID` | PROBE |
| PROBE | `ID` = 0x5A | write `RATE`, `CHEN`, `WMARK`; read back; set `RUN` | CONFIGURE |
| PROBE / CONFIGURE | wrong value, error or timeout | count | RECOVER |
| CONFIGURE | read-back matches | reset expected sequence numbers | RUN_IDLE |
| RUN_IDLE | drdy flag, or line low, or 8 ms without progress | read `CTRL`..`FIFO_COUNT` | READ_STATUS |
| READ_STATUS | `FAULT`, or `CTRL.RUN` = 0, or `RATE` changed, or count > 32 | device reset or bad | RECOVER |
| READ_STATUS | ok, count > 0 | note `OVERRUN` (clear it after the burst), start burst of `count` | READ_FIFO |
| READ_STATUS | ok, count = 0 | | RUN_IDLE |
| READ_FIFO | done | check CRC and sequence, push to ring; **if `DRDY` still low, read status again** | RUN_IDLE or READ_STATUS |
| any busy state | transfer not complete in 5 ms | abort | RECOVER |
| RECOVER | retries < 3 | `SRST`, deadline +2.5 ms | RESET_WAIT |
| RECOVER | retries exhausted | report | FAILED |
| any | `xv4_stop` | abort transfer | STOPPED |

`retries` clears after one second of good data. Three attempts of a few milliseconds each are
well inside the 100 ms budget.

The trap: `DRDY` is a level. If samples arrive during a drain and the count never drops below
the watermark, no new edge occurs and an edge-only driver stops forever. Re-reading the level
after every drain, plus the 8 ms progress timeout, closes it.

Concurrency: ISRs only set `volatile` flags. `xv4_process` clears a flag **before** acting on
it, so an event arriving afterwards is not lost. Ring indices and statistics are touched only in
main context. On a multi-core or cached DMA platform, `volatile` is not enough: add the
platform's barriers and cache maintenance inside the operations.

Shared bus: `xfer_start` returns `XV4_ERR_BUSY`; the driver stays in its state and retries on
the next `xv4_process`, with the same deadline, so starvation is detected too.

## Errors

| Failure | Detection | Response | Caller sees |
|---|---|---|---|
| FIFO overrun | `OVERRUN` bit, sequence gap | clear bit, continue | counter, `gap_before` |
| Corrupt sample | CRC | drop sample | `crc_errors`, `gap_before` on next |
| Lost samples | sequence mismatch | resynchronise | `seq_gaps`; a loss of exactly 4 per channel is invisible to 2 bits, so `OVERRUN` is also needed |
| Silent device | bytes read as all 0x00 or 0xFF, `CTRL.RUN` not set, progress timeout | recover | `recoveries`, then FAILED |
| Spontaneous reset | `CTRL`/`RATE` read back as 0 | recover | `recoveries`, gap |
| Transfer error | completion flag | retry once, then recover | `xfer_errors` |
| `DRDY` stuck low | repeated drains return count 0 | bound drains per `process` call; recover after several | counter |
| Application too slow | ring full | drop newest, mark gap | `ring_overflows` |

## Test plan

Fake device: a struct holding registers and a FIFO, implementing `xv4_ops_t`; the test advances
the clock and decides when completion and `DRDY` callbacks fire.

1. Normal init reaches RUN_IDLE; writes occur in the expected order.
2. Wrong `ID` three times ends in FAILED.
3. No response during the first 2 ms: no `ID` read is attempted early.
4. One watermark of good samples: 16 delivered, channels and values correct.
5. Flipped bit in one sample: 15 delivered, one CRC error, next marked.
6. `OVERRUN` set: counted once, then cleared.
7. Sequence jump of 1 and of 3: one gap each.
8. Samples keep arriving during the drain (`DRDY` stays low, no new edge): draining continues.
9. `DRDY` edge never delivered: progress timeout starts a read.
10. Completion never arrives: abort called, recovery starts.
11. Device reset during run: detected within 10 ms, reconfigured.
12. `XV4_ERR_BUSY` from the bus: no state corruption, later success.
13. Microsecond counter wraps across a deadline: timeouts still correct (compare by unsigned
    difference).
14. `xv4_stop` during a burst: late completion is ignored.
15. Ring full: oldest data intact, overflow counted.

Hardware only: SPI mode and clock edges, and ISR duration (logic analyzer, toggle a spare pin,
under 5 µs); longest `xv4_process` time (cycle counter, under 50 µs); a one-hour run with
`device_overruns` = 0; unplugging `MISO` recovers or reports within 100 ms.

## Alternatives

| Alternative | Why not here | When it wins |
|---|---|---|
| Blocking transfers in `process` | a 98 µs burst breaks the 50 µs rule | low rate, no other work, simplest code |
| Start the burst directly from the `DRDY` ISR | more ISR/main shared state, harder to test | deadline close to interrupt latency |
| Callback per sample | application code runs inside the driver's state machine | very small consumers, no buffering wanted |
| Opaque handle from a static pool | hides fields but fixes the instance count | a library with a stable binary interface |
| Poll every 4 ms without `DRDY` | jitter eats margin | no interrupt line available |
