---
id: kb-moc-protocols
title: "Map of content: protocols"
type: moc
domain: embedded
tags: [protocols, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [protocols map, serial buses map]
sources: [tb-4-10-uart, tb-4-11-spi, tb-4-12-i2c, tb-4-13-can-bus, tb-4-14-usb-fundamentals]
---

# Map of content: protocols

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `protocols/` directory.

## Asynchronous serial and electrical layers

- [[uart]]: open this when bytes over TX/RX are wrong or missing.
- [[rs-232-vs-ttl]]: open this when you are about to plug a serial port into a pin.
- [[rs-485]]: open this when you need a long or multi-drop wired link.
- [[baud-rate-and-timing-error]]: open this when output is garbage or you are computing a divider.
- [[flow-control]]: open this when bytes are dropped under load or a port hangs.

## On-board buses

- [[spi]]: open this when wiring or reading a clocked peripheral with chip select.
- [[spi-modes]]: open this when SPI data looks shifted by a bit.
- [[i2c]]: open this when a sensor does not ACK or the bus is stuck.
- [[i2c-addressing-and-pullups]]: open this when choosing resistors or decoding an address.
- [[one-wire]]: open this when talking to a DS18B20-style sensor.
- [[usb-basics]]: open this when a device will not enumerate or you need a transfer type.

## CAN

- [[can-bus]]: open this when starting with CAN or checking the wiring.
- [[can-frame-format]]: open this when estimating bus load or reading a capture.
- [[can-bit-timing]]: open this when computing prescaler and segments.
- [[can-error-handling]]: open this when a node goes error passive or bus off.

## Framing, integrity and encoding

- [[packet-framing-strategies]]: open this when deciding where messages start and end in a byte stream.
- [[cobs-framing]]: open this when you want a delimiter with bounded overhead.
- [[slip-framing]]: open this when you meet the simple escape-based framing.
- [[crc]]: open this when detecting corruption in a frame or image.
- [[checksums-vs-crcs]]: open this when choosing how strong a check must be.
- [[serialization-and-byte-order]]: open this when putting multi-byte values on a wire.

## Reliability and protocol design

- [[protocol-state-machines]]: open this when writing the receive or session logic.
- [[acknowledgement-and-retry]]: open this when messages must not be silently lost.
- [[heartbeat-and-liveness]]: open this when you must notice a dead peer.
- [[protocol-versioning]]: open this when old and new firmware must interoperate.

## Application protocols

- [[modbus]]: open this when talking to industrial equipment.
- [[mqtt]]: open this when publishing telemetry through a broker.

## Suggested reading order

1. [[uart]], [[baud-rate-and-timing-error]], [[rs-232-vs-ttl]], [[flow-control]]
2. [[spi]], [[spi-modes]], [[i2c]], [[i2c-addressing-and-pullups]], [[one-wire]]
3. [[serialization-and-byte-order]], [[packet-framing-strategies]], [[slip-framing]], [[cobs-framing]], [[checksums-vs-crcs]], [[crc]]
4. [[protocol-state-machines]], [[acknowledgement-and-retry]], [[heartbeat-and-liveness]], [[protocol-versioning]]
5. [[rs-485]], [[modbus]], [[can-bus]], [[can-frame-format]], [[can-bit-timing]], [[can-error-handling]]
6. [[usb-basics]], [[mqtt]]

## Textbook chapters

`tb-4-10-uart`, `tb-4-11-spi`, `tb-4-12-i2c`, `tb-4-13-can-bus`, `tb-4-14-usb-fundamentals`, `tb-5-09-signal-integrity`, `tb-5-14-test-equipment-oscilloscopes-logic-analyzers`, `tb-6-13-application-protocols-and-mqtt`.

## Reference sheets

- [[sheet-serial-protocol-comparison]]
- [[sheet-crc-parameters]]
- [[sheet-ascii-table]]

## Procedures

- [[procedure-debug-uart-no-output]]
- [[procedure-debug-spi-bus]]
- [[procedure-debug-i2c-bus]]
- [[procedure-debug-can-bus]]

## Snippets

- [[snippet-crc8-bitwise]]
- [[snippet-fletcher16]]
- [[snippet-endianness-swap]]
- [[snippet-read-le-be-integers]]
- [[snippet-hex-dump]]

## Related

- [[moc-embedded]]
- [[moc-electronics]]
- [[moc-networking]]
