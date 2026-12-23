---
id: kb-uart
title: "UART (Universal Asynchronous Receiver/Transmitter)"
type: note
domain: embedded
tags: [uart, serial, protocols]
difficulty: 2
status: draft
prerequisites: []
next: [baud-rate-and-timing-error, flow-control]
verified: false
updated: 2026-12-23
aliases: [UART, serial port]
sources: [tb-4-10-uart]
---

# UART (Universal Asynchronous Receiver/Transmitter)

A UART (Universal Asynchronous Receiver/Transmitter) sends bytes over one wire per direction with no clock line. Both ends agree beforehand on the bit rate and format; the receiver resynchronises on the falling edge of each start bit and samples near the middle of every following bit.

## Frame

```
idle  start  D0 D1 D2 D3 D4 D5 D6 D7  [parity]  stop  idle
 1      0    <---- LSB first ---->                1     1
```

`8N1` means 8 data bits, no parity, 1 stop bit: 10 bit times per byte, so

$$\text{bytes per second} = \frac{\text{baud}}{10} \quad (115200 \Rightarrow 11520)$$

## Wiring

TX of one device goes to RX of the other, both directions, plus a common ground. Logic-level UART idles high at the device supply voltage; [[rs-232-vs-ttl|RS-232]] and [[rs-485|RS-485]] are different electrical layers that carry the same frame.

## Receive errors (STM32F446 `USART_SR` bits, RM0390)

| Flag | Meaning | Usual cause |
|---|---|---|
| `FE` framing | stop bit read as 0 | wrong baud rate, line break, noise |
| `NE` noise | samples of one bit disagreed | noise, marginal baud |
| `ORE` overrun | new byte arrived before the old one was read | receive service too slow |
| `PE` parity | parity mismatch | noise or format mismatch |

UART has no addressing, no acknowledgement and no message boundaries. Add them with [[packet-framing-strategies]] and a [[crc]]. For continuous reception use an interrupt or [[dma]] feeding a [[ring-buffer]].

## Pitfalls

- TX wired to TX. Nothing is damaged in most logic-level cases, but nothing is received.
- No shared ground: works on the bench through a USB cable, fails on separate supplies.
- Connecting an RS-232 port (negative and positive voltages) straight to a microcontroller pin.
- Treating one `read` as one message. A byte stream can split or merge messages arbitrarily.
- Ignoring `ORE`: on STM32F4 it must be cleared (read `USART_SR` then `USART_DR`), or the interrupt keeps firing.

## Related

- [[baud-rate-and-timing-error]]
- [[flow-control]]
- [[rs-232-vs-ttl]]
- [[procedure-debug-uart-no-output]]
- [[sheet-serial-protocol-comparison]]
