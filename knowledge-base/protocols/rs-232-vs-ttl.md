---
id: kb-rs-232-vs-ttl
title: "RS-232 versus logic-level (TTL) serial"
type: note
domain: embedded
tags: [uart, rs-232, levels]
difficulty: 2
status: draft
prerequisites: [uart]
next: [rs-485]
verified: false
updated: 2026-12-23
aliases: [TTL serial, RS-232]
sources: [tb-4-10-uart]
---

# RS-232 versus logic-level (TTL) serial

RS-232 and "TTL serial" carry the same [[uart|UART]] bit frame with different voltages. TTL serial is the informal name for UART signals at the chip's own logic levels (0 V and 3.3 V or 5 V, idle high). RS-232 (TIA-232) is a cable interface that uses bipolar voltages and inverted sense.

| Property | Logic-level UART | RS-232 |
|---|---|---|
| Logic 1 (idle, "mark") | near VDD | negative voltage |
| Logic 0 ("space") | near 0 V | positive voltage |
| Driver output | 0 to VDD | magnitude 5 V to 15 V |
| Receiver threshold | set by the chip's $V_{IL}$, $V_{IH}$ | must resolve +3 V and -3 V |
| Typical connector | pin header | DE-9 |
| Topology | point to point | point to point |

A level translator (the MAX3232 family is a common 3.3 V capable example) both shifts the voltage and inverts. It generates the positive and negative rails with a charge pump, which needs the external capacitors its datasheet specifies.

## Identifying an unknown port

Measure TX to ground with a multimeter while nothing is being sent:

- About +3.3 V or +5 V: logic-level UART.
- A clearly negative voltage (for example -5 V to -12 V): RS-232.
- Near 0 V: not a TX pin, or the device is off.

## DE-9 pins (computer side, called DTE)

Pin 2 receives, pin 3 transmits, pin 5 is ground, pins 7 and 8 are RTS and CTS. A "null modem" cable crosses transmit and receive to join two computers.

## Pitfalls

- Buying a "USB to serial" adapter without checking whether it outputs RS-232 or logic levels.
- Connecting RS-232 directly to a microcontroller: negative voltage beyond the pin's absolute maximum rating can destroy it.
- Trying to invert in software: the UART peripheral expects idle high at the pin unless it offers an inversion option.
- Using a 5 V adapter on a pin that is not 5 V tolerant; see [[level-shifting]].

## Related

- [[uart]]
- [[rs-485]]
- [[level-shifting]]
- [[logic-families-and-thresholds]]
- [[multimeter-usage]]
