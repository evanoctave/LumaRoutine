---
id: kb-flow-control
title: "Serial flow control"
type: note
domain: embedded
tags: [uart, flow-control, serial]
difficulty: 2
status: draft
prerequisites: [uart]
next: []
verified: false
updated: 2026-12-23
aliases: [RTS/CTS, XON/XOFF]
sources: [tb-4-10-uart]
---

# Serial flow control

Flow control is how a receiver tells a sender to pause before receive storage overflows. It is needed whenever data can arrive faster than it is consumed, even briefly.

| Method | Signal | Cost | Limits |
|---|---|---|---|
| None | - | nothing | receiver must always keep up |
| Hardware RTS/CTS | two extra wires | wires and pins | point to point |
| Software XON/XOFF | bytes `0x11` (resume) and `0x13` (pause) in the data | no wires | unsafe for binary data without escaping |
| Protocol level | acknowledgements, credits or windows | protocol work | works across any link |

RTS means Request To Send and CTS means Clear To Send. In modern usage each side drives RTS to say "I can receive", wired to the other side's CTS, which gates its transmitter. The signals are active low. STM32F4 USARTs do this in hardware through the `RTSE` and `CTSE` bits of `USART_CR3`, on instances that have the pins.

## Sizing the buffer

The buffer must absorb everything that arrives during the longest time the consumer is not draining it:

$$N \ge \frac{\text{baud}}{10} \times t_{stall}$$

At 115200 8N1 a 10 ms stall (for example a flash write) accumulates about 116 bytes. With flow control, assert "stop" while there is still headroom: the sender finishes the byte in progress, and USB serial adapters or host software may send more than one.

## Pitfalls

- Enabling hardware flow control on one side only: a floating or deasserted CTS makes the transmitter wait forever, which looks like a dead port.
- Using XON/XOFF with binary data, where `0x11` and `0x13` occur naturally.
- Believing a bigger buffer fixes a sender that is faster on average. It only delays the overflow.
- Never counting dropped bytes. Keep an overflow counter so loss is visible.

## Related

- [[uart]]
- [[ring-buffer]]
- [[backpressure]]
- [[acknowledgement-and-retry]]
- [[dma]]
