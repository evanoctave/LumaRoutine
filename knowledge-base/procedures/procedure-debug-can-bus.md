---
id: kb-procedure-debug-can-bus
title: "Procedure: debug a CAN bus"
type: procedure
domain: embedded
tags: [procedure, can, serial-bus]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [CAN triage]
sources: [tb-4-13-can-bus, tb-5-09-signal-integrity]
---

# Procedure: debug a CAN bus

## When to use
No frames are received on a Controller Area Network (CAN), transmit mailboxes never empty, or a node goes error-passive or bus-off.

## What you need
Multimeter, scope or CAN adapter, both transceivers' datasheets, the bit-timing settings of every node.

Safety: measure termination with power off. Low-voltage benches only; do not probe a vehicle's bus to experiment ([[authorized-testing-and-scope]]).

## Decision path
```mermaid
flowchart TD
  A["CAN failing"] --> B{"About 60 ohm CANH to CANL?"}
  B -->|no| C["Fix termination or wiring"]
  B -->|yes| D{"Internal loopback passes?"}
  D -->|no| E["Controller clock, init, filters"]
  D -->|yes| F{"Second node ACKing?"}
  F -->|no| G["Transceiver mode, bit rate"]
  F -->|yes| H{"Errors still counting?"}
  H -->|yes| I["Timing, stubs, ground"]
  H -->|no| J["Check filters and IDs"]
```

## Steps
1. **Termination, power off.** Measure CANH to CANL. Healthy: about 60 ohm (two 120 ohm resistors, one at each end). About 120: one missing. About 40: one too many. Open: broken wire.
2. **Wiring.** CANH to CANH, CANL to CANL, common ground reference, transceiver present on each node (a microcontroller's CAN pins cannot drive the bus directly). Check transceiver supply and standby/silent pin.
3. **Loopback.** Set the controller to loopback plus silent mode (`LBKM` and `SILM` in STM32 `CAN_BTR`). Healthy: a sent frame is received. On STM32 bxCAN nothing reaches a FIFO until a receive filter is active.
4. **Bit rate.** Verify on every node $\text{baud} = f_{CAN} / (\text{prescaler} \times N_{tq})$ with similar sample points ([[can-bit-timing]]). For example 45 MHz / (5 x 18) = 500 kbit/s.
5. **At least two active nodes.** A lone transmitter gets no acknowledgement (ACK), retransmits forever and becomes error-passive. A listener in silent mode does not ACK.
6. **Scope the bus.** Healthy: recessive both lines near 2.5 V; dominant CANH near 3.5 V and CANL near 1.5 V (high-speed CAN, ISO 11898-2 levels). Only one line moving: wiring or damaged transceiver.
7. **Read the error status.** In STM32 `CAN_ESR`: `TEC` and `REC` counters, `EPVF`, `BOFF`, and the last error code `LEC`:

| LEC | Error | First suspect |
|---|---|---|
| 1 | stuff | bit rate, noise |
| 2 | form | bit rate, noise |
| 3 | acknowledgement | no other active node |
| 4 / 5 | bit recessive / dominant | transceiver, wiring, ID collision |
| 6 | CRC | noise, sample point |

8. **Frames on the wire but not in the application:** check filter mask, standard versus extended ID, interrupt enable and FIFO release.
9. **Recover from bus-off** deliberately (automatic or software, with back-off) after removing the cause ([[can-error-handling]]).

On Linux with an adapter: `ip link set can0 up type can bitrate 500000`, then `candump can0` (can-utils), `ip -details -statistics link show can0`.

## Common dead ends
- Tuning filters before loopback and termination are proven.
- Long star wiring at high bit rates; use a line with short stubs.

## Pitfalls
- Module boards often carry their own 120 ohm resistor.
- Two nodes sending the same identifier with different data.

## Related
[[can-bus]], [[can-frame-format]], [[can-bit-timing]], [[can-error-handling]], [[transmission-lines-and-termination]], [[procedure-measure-with-oscilloscope]]
