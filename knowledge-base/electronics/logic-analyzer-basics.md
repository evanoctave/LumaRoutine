---
id: kb-logic-analyzer-basics
title: Logic Analyzer Basics
type: note
domain: electronics
tags: [logic-analyzer, protocol-decode, sigrok]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [LA]
sources: [tb-5-14-test-equipment-oscilloscopes-logic-analyzers]
---

# Logic Analyzer Basics

A logic analyzer records several digital channels as 0 or 1 against one threshold and can decode protocols such as UART (universal asynchronous receiver/transmitter), SPI (Serial Peripheral Interface), I2C (Inter-Integrated Circuit) and CAN (Controller Area Network). Use it for **what was sent and when**; use an oscilloscope for **what the waveform looks like**.

## Sample rate

Timing resolution is $1/f_s$. Sample at least 4-10 times the fastest bit or clock rate.

| Signal | Comfortable minimum |
|---|---|
| UART 115200 baud (bit = 8.68 us) | 1 MS/s (about 8.7 samples per bit) |
| I2C 400 kHz | 4 MS/s |
| SPI 1 MHz clock | 8 MS/s |

MS/s is million samples per second. Record length in seconds = samples / $f_s$.

## Command line with sigrok

For a low-cost analyzer supported by the `fx2lafw` driver (commands not run here; check `sigrok-cli --help` on your version):

```bash
sigrok-cli --scan
sigrok-cli -d fx2lafw --config samplerate=4M --samples 4M \
    -P uart:rx=D0:baudrate=115200 -o capture.sr
```

PulseView is the graphical front end.

## Setup

1. Connect analyzer ground to target ground first.
2. Confirm the signal voltage is within the analyzer's input rating.
3. Name channels, set a trigger (falling edge on chip select or UART start bit).
4. Capture, then configure the decoder: baud rate and format, or SPI polarity and phase.

## Pitfalls

- Connecting RS-232 or a 12 V signal directly to a 3.3 V/5 V input.
- Wrong SPI mode in the decoder: plausible but shifted bytes.
- Sampling too slowly, so pulses vanish or widths quantise.
- Long unpaired clip leads causing crosstalk at fast rates, which looks like a firmware glitch.
- Trusting clean digital traces while the real edge is ringing across the threshold.

## Related

- [[oscilloscope-basics]]
- [[uart]]
- [[spi-modes]]
- [[i2c]]
- [[logic-families-and-thresholds]]
- [[procedure-debug-uart-no-output]]
- [[procedure-debug-spi-bus]]
- [[procedure-debug-i2c-bus]]
