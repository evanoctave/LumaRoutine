---
id: kb-can-error-handling
title: "CAN error handling and bus-off"
type: note
domain: embedded
tags: [can, errors]
difficulty: 4
status: draft
prerequisites: [can-frame-format]
next: []
verified: false
updated: 2026-12-23
aliases: [bus-off, error passive, TEC, REC]
sources: [tb-4-13-can-bus]
---

# CAN error handling and bus-off

Every CAN (Controller Area Network) node checks every frame. A node that detects a fault sends an error frame, which destroys the current frame for all nodes, and the transmitter retransmits. Two counters, transmit (TEC) and receive (REC), make a faulty node progressively remove itself.

## Detected errors

| Error | Condition |
|---|---|
| Bit | transmitter reads back a different level (outside arbitration and ACK slot) |
| Stuff | six equal bits where stuffing applies |
| CRC (cyclic redundancy check) | computed value differs |
| Form | a fixed-format bit is wrong |
| Acknowledgement | transmitter sees no dominant ACK |

## Fault states

| State | Condition | Behaviour |
|---|---|---|
| Error active | TEC and REC at most 127 | sends dominant error flags |
| Error passive | TEC or REC above 127 | sends recessive error flags, waits longer before retransmitting |
| Bus off | TEC above 255 | does not take part |

In general a transmit error adds 8 to TEC, a receive error adds 1 to REC and each success subtracts 1; the specification lists exceptions. Leaving bus off requires 128 occurrences of 11 consecutive recessive bits.

**Lone node**: unacknowledged transmission raises TEC until error passive, where it stops rising. A single node therefore retries forever but does not go bus off. Bus off points to a wrong bit rate, wiring or transceiver fault.

## Where to look on STM32F446

`CAN_ESR`: `TEC`, `REC`, last error code `LEC`, and flags `EWGF` (warning, a counter at 96 or more), `EPVF` (passive), `BOFF`. `ABOM` in `CAN_MCR` selects automatic bus-off recovery. Log these before changing anything.

## Pitfalls

- Ignoring the counters and seeing only "messages sometimes late": retransmission hides a marginal bus.
- Restarting immediately and endlessly after bus off, which lets a broken node disrupt the others. Delay, limit and report ([[retry-with-backoff]]).
- Treating hardware acknowledgement as application delivery. Use [[acknowledgement-and-retry]] and [[heartbeat-and-liveness]] where loss matters.
- Debugging software first. Check termination, ground, bit timing and transceiver enable pins first.

## Related

- [[can-bus]]
- [[can-frame-format]]
- [[can-bit-timing]]
- [[heartbeat-and-liveness]]
- [[procedure-debug-can-bus]]
