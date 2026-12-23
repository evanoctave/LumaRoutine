---
id: kb-procedure-debug-spi-bus
title: "Procedure: debug an SPI bus"
type: procedure
domain: embedded
tags: [procedure, spi, serial-bus]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [SPI triage]
sources: [tb-4-11-spi, tb-5-14-test-equipment-oscilloscopes-logic-analyzers]
---

# Procedure: debug an SPI bus

## When to use
An SPI (Serial Peripheral Interface) device returns all 0x00 or 0xFF, shifted bits, or works only sometimes.

## What you need
Logic analyzer or 4-channel scope, the device's timing diagram, an identity register to read.

Safety: match I/O voltages before connecting ([[level-shifting]]); 3.3 V logic only unless the datasheet says tolerant.

## Decision path
```mermaid
flowchart TD
  A["SPI failing"] --> B{"Loopback MOSI to MISO ok?"}
  B -->|no| C["Controller config or pins"]
  B -->|yes| D{"CS, SCK, MOSI correct at device?"}
  D -->|no| E["Wiring, CS handling"]
  D -->|yes| F{"MISO driven with data?"}
  F -->|no| G["Device power, reset, command"]
  F -->|wrong| H["Mode, bit order, speed"]
```

## Steps
1. **Lower the clock** to about 1 MHz or less. If the problem disappears, it is timing or signal integrity (step 7).
2. **Loopback.** Disconnect the device, wire MOSI to MISO, send a known pattern such as `0xA5 0x3C`. Healthy: the same bytes come back. Otherwise fix pin alternate functions, peripheral clock, controller mode and software chip-select setup.
3. **Capture CS, SCK, MOSI, MISO** at the device pins. Healthy: CS low before the first edge and high only after the last, exactly 8 (or 16) clocks per word.
4. **CS released early** is the usual firmware bug: the transmit buffer being empty does not mean shifting is done. Wait for not-busy before raising CS.
5. **Check the mode** against the datasheet diagram: CPOL is the idle clock level, CPHA selects the first or second edge for sampling ([[spi-modes]]). Healthy: data is stable at the sampling edge. A result shifted by one bit (`0x68` read as `0x34` or `0xD0`) means wrong edge or mode.
6. **Read the identity register.** Follow the command format exactly: read flag bit, address, dummy bytes. Healthy: the documented constant. All 0xFF: MISO floating high or device not selected. All 0x00: MISO held low, device unpowered or in reset. Put a pull-up on MISO temporarily to tell floating from driven.
7. **Signal quality.** Scope SCK at the receiver with a short ground ([[procedure-measure-with-oscilloscope]]). Healthy: one clean transition per edge. Ringing that crosses the threshold causes double clocks: shorten wires, add ground wires, lower drive speed, add a series resistor near the driver ([[transmission-lines-and-termination]]).
8. **Multiple devices.** Only the selected one may drive MISO. Deselect all chip selects (drive high) during initialisation; then add devices one at a time.

## Reading the capture
| Observation | Cause |
|---|---|
| No SCK | peripheral not enabled; in controller mode no write, no clock |
| Bytes reversed bitwise | LSB-first versus MSB-first |
| Correct first transfer only | status flags or overrun not cleared |
| Response one transfer late | normal for full-duplex command/response devices |

## Common dead ends
- Trying all four modes and keeping the one that "sort of works" without reading the timing diagram.
- Long unshielded jumper wires blamed on firmware.

## Pitfalls
- Reading without clocking: the controller must transmit a dummy byte to receive one.
- Forgetting that some devices limit read speed below write speed.

## Related
[[spi]], [[spi-modes]], [[logic-analyzer-basics]], [[signal-integrity-basics]], [[dma]], [[sheet-serial-protocol-comparison]]
