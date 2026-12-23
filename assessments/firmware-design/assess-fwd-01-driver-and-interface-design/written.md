---
id: assess-fwd-01-sheet
title: "Requirements sheet: XV-4 acquisition driver"
type: assessment
domain: embedded
tags: [assessment, requirements]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: "the XV-4 is fictional"
updated: 2026-12-23
---

# Requirements sheet: XV-4 acquisition driver

The **XV-4 is an invented chip**. Everything you may assume about it is on this page. Where the
page is silent or ambiguous, write down the assumption you make; that is part of the task.

## Device description

4-channel, 12-bit data acquisition chip on SPI (mode 0, MSB first, at most 4 MHz, chip select
active low). The first byte of a transaction is `R/W` (bit 7, 1 = read) and a register address
(bits 6..0). Further bytes are data; the address auto-increments except at `FIFO_DATA`.

| Address | Register | Meaning |
|---|---|---|
| 0x00 | `ID` | reads 0x5A |
| 0x01 | `CTRL` | bit 0 `RUN`; bit 1 `SRST` (self-clearing) |
| 0x02 | `RATE` | 0 off, 1 100, 2 500, 3 1000 samples/s per channel |
| 0x03 | `CHEN` | bits 3..0 enable channels |
| 0x04 | `WMARK` | 1..32 samples |
| 0x05 | `STATUS` | bit 0 `DRDY`; bit 1 `OVERRUN` (write 1 to clear); bit 2 `FAULT` (internal error; only reset clears it) |
| 0x06 | `FIFO_COUNT` | samples waiting, 0..32 |
| 0x10 | `FIFO_DATA` | burst read, 3 bytes per sample |

A sample is: byte 0 = channel (bits 7..6), per-channel sequence number modulo 4 (bits 5..4),
data bits 11..8 (bits 3..0); byte 1 = data bits 7..0; byte 2 = CRC-8 (polynomial 0x07) of bytes
0 and 1. The FIFO holds 32 samples; when full, the oldest is discarded and `OVERRUN` sets.
The `DRDY` pin is low **for as long as** `FIFO_COUNT >= WMARK`. After power-up or `SRST` the chip
does not respond for up to 2 ms and all registers hold zero afterwards.

## Platform

A single-core MCU, no operating system (but the driver must not prevent use under one). The
platform gives you: an asynchronous SPI transfer (start it; a completion interrupt reports
success or error), a GPIO edge interrupt on `DRDY`, a function to read the `DRDY` level, and a
free-running 32-bit microsecond counter.

## Requirements

1. All four channels at 1000 samples/s.
2. No silent data loss: every lost or corrupted sample is counted and visible to the application.
3. No public function blocks for more than 50 µs.
4. Each interrupt handler does at most 5 µs of work.
5. The driver logic is testable on a PC with no hardware.
6. A device that stops answering, or resets by itself, is recovered or reported within 100 ms.
7. No dynamic allocation. Two XV-4 chips may share one SPI bus.
8. The application can tell when each sample was taken, to within 2 ms.

## Deliverables

1. **Interface** (`.h`): types, functions, the platform abstraction, error codes. State for each
   function which context may call it and what happens when it is misused.
2. **Timing and buffering analysis**: chosen watermark, service deadline, bus load, buffer sizes.
3. **State machine**: states, events, transitions, actions and timeouts, including failure paths.
4. **Error handling table**: each failure, how it is detected, response, what the caller sees.
5. **Test plan**: host tests with a fake device (at least 12 named cases with stimulus and
   expected result), plus what only hardware can show and how you would measure it.
6. **Decisions**: two alternatives you rejected and why.
