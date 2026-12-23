---
id: kb-procedure-debug-uart-no-output
title: "Procedure: UART shows no output"
type: procedure
domain: embedded
tags: [procedure, uart, serial]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [silent serial console]
sources: [tb-4-10-uart, tb-4-19-stm32-development]
---

# Procedure: UART shows no output

## When to use
The serial terminal shows nothing, or garbage, from a UART (Universal Asynchronous Receiver-Transmitter).

## What you need
Scope or logic analyzer, multimeter, the pin alternate-function table of the datasheet, a 3.3 V USB-serial adapter or on-board virtual COM port.

Safety: never connect RS-232 voltage levels to a 3.3 V pin ([[rs-232-vs-ttl]]). Join grounds; do not join two supplies.

## Decision path
```mermaid
flowchart TD
  A["No output"] --> B{"Edges on TX pin?"}
  B -->|no| C["Firmware: clocks, pin mux, enable bits"]
  B -->|yes| D{"Edges at adapter RX?"}
  D -->|no| W["Wiring, level, ground"]
  D -->|yes| E{"Bit width matches baud?"}
  E -->|no| F["Fix clock and divider"]
  E -->|yes| G["Host: port, settings, flow control"]
```

## Steps
1. **Is the code running?** Toggle an LED next to the print call or set a breakpoint there. Healthy: it is hit. If not, the bug is earlier ([[startup-code]], [[procedure-debug-hardfault]]).
2. **Probe TX at the chip pin** while sending `U` (0x55) continuously; with 8N1 it is a square wave. Healthy: idles high at about 3.3 V with low pulses. Idle low or floating: pin not in alternate-function mode.
3. **If no edges**, read registers in the debugger: GPIO port clock enabled, pin in alternate-function mode with the right AF number, UART clock enabled, `UE` and `TE` set in `CR1`. On NUCLEO-F446RE the ST-LINK virtual COM port is USART2 on PA2 (TX) and PA3 (RX), AF7.
4. **Measure one bit time.** Healthy: $t_{bit} = 1/\text{baud}$, for example 8.68 us at 115200 baud. Wrong width: your divider used the wrong bus clock; compare with [[baud-rate-and-timing-error]] and [[clock-trees-and-plls]].
5. **Probe at the far end.** TX of one side goes to RX of the other. Healthy: the same waveform. Missing: swapped wires, open solder bridge, no common ground.
6. **Loopback the adapter** (its TX to its RX) and type. Healthy: characters echo. If not, the fault is the adapter, driver or port name.
7. **Check the host.** `ls /dev/ttyACM* /dev/ttyUSB*` (Linux), `ls /dev/cu.*` (macOS). Open with `screen /dev/ttyACM0 115200`. Set 8N1, flow control off. Permission denied on Linux: add yourself to the group that owns the device (`ls -l`).
8. **Only `printf` fails?** Newlib needs `_write` retargeted and may buffer until a newline ([[newlib-and-syscalls]]). Send one byte with your raw transmit function to separate the two.

## Reading garbage
| Symptom | Likely cause |
|---|---|
| Consistently wrong characters | baud or clock mismatch |
| Occasional corruption | marginal baud error, noise, missing ground |
| Every byte inverted or nonsense | RS-232 level or inverted polarity |
| First character lost | transmitter enabled just before sending |
| Text truncated before reset or sleep | did not wait for transmission complete (`TC`) |

## Common dead ends
- Rewriting the driver before looking at the pin.
- Two programs holding the same serial port, each getting some bytes.
- A charge-only USB cable.

## Pitfalls
- Waiting on `TXE` with no timeout hides a disabled clock as a hang.
- Treating `TXE` (data register free) as `TC` (last bit left the wire).

## Related
[[uart]], [[gpio-modes]], [[flow-control]], [[printf-debugging-and-logging]], [[logic-analyzer-basics]], [[oscilloscope-basics]]
