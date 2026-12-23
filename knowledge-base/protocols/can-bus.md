---
id: kb-can-bus
title: "CAN (Controller Area Network) bus"
type: note
domain: embedded
tags: [can, serial, bus]
difficulty: 3
status: draft
prerequisites: [uart]
next: [can-frame-format, can-bit-timing]
verified: false
updated: 2026-12-23
aliases: [CAN, CAN 2.0]
sources: [tb-4-13-can-bus]
---

# CAN (Controller Area Network) bus

CAN (Controller Area Network, ISO 11898) is a multi-controller broadcast bus on a differential pair. Frames carry a message identifier, not a destination address: every node sees every frame and filters by identifier. Error detection, acknowledgement and retransmission are done by the controller hardware.

## Two chips are needed

```
MCU CAN controller --TX/RX (logic level)--> CAN transceiver --CANH/CANL--> bus
```

## Dominant and recessive

| State | Logic bit | CANH / CANL (high-speed CAN, nominal) |
|---|---|---|
| Dominant | 0 | about 3.5 V / 1.5 V |
| Recessive | 1 | both about 2.5 V |

Any node driving dominant wins. Terminate with 120 Ω at each physical end; a powered-off bus should measure about 60 Ω between CANH and CANL.

## Arbitration

Nodes may start together. Each transmits its identifier and reads the bus back. A node that sends recessive but reads dominant has lost, stops, and retries later. Nothing is corrupted, and the **lowest identifier has the highest priority**.

## Variants

| | Classic CAN | CAN FD (flexible data-rate) |
|---|---|---|
| Data per frame | 0 to 8 bytes | 0 to 64 bytes |
| Bit rate | up to 1 Mbit/s | faster data phase possible |

The STM32F446 `bxCAN` peripheral is classic CAN only.

## Bring-up

Use loopback mode (`LBKM` in `CAN_BTR`) to check software without a bus. On a real bus at least one other active node at the same bit rate must acknowledge, or the transmitter retries continuously.

## Pitfalls

- Connecting MCU pins directly to CANH/CANL without a transceiver.
- Testing with a single node and concluding the driver is broken.
- Missing termination, or three terminators.
- Two nodes transmitting the same identifier with different data: arbitration cannot separate them and error frames follow.
- On STM32 `bxCAN`, configuring no acceptance filter: no frame is received.

## Related

- [[can-frame-format]]
- [[can-bit-timing]]
- [[can-error-handling]]
- [[rs-485]]
- [[procedure-debug-can-bus]]
