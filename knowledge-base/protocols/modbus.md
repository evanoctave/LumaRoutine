---
id: kb-modbus
title: "Modbus"
type: note
domain: embedded
tags: [modbus, industrial, rs-485]
difficulty: 2
status: draft
prerequisites: [kb-rs-485, kb-crc]
next: []
verified: false
updated: 2026-12-23
aliases: [Modbus RTU, Modbus TCP]
sources: [tb-4-10-uart, tb-6-13-application-protocols-and-mqtt]
---

# Modbus

Modbus is a request/response protocol for reading and writing bits and 16-bit registers in industrial devices. One client (historically "master") asks; an addressed server ("slave") answers. Modbus RTU is the binary serial form, usually over [[rs-485]]; Modbus TCP carries the same requests over [[tcp]] port 502.

## RTU frame

```
[ address 1 ][ function 1 ][ data 0..252 ][ CRC lo ][ CRC hi ]   max 256 bytes
```

Addresses 1 to 247 name one server; 0 is broadcast, which gets no reply. Register fields are big-endian, but the CRC-16/MODBUS is sent low byte first.

Example: read 10 holding registers from address 0 of server 1: `01 03 00 00 00 0A C5 CD`.

## Common function codes

| Code | Operation |
|---|---|
| 0x01 / 0x02 | read coils / discrete inputs |
| 0x03 / 0x04 | read holding / input registers (at most 125) |
| 0x05 / 0x06 | write single coil / register |
| 0x0F / 0x10 | write multiple coils / registers |

An error reply sets the top bit of the function code (0x03 becomes 0x83) and carries an exception code: 01 illegal function, 02 illegal data address, 03 illegal data value, 04 server device failure.

## RTU timing

Frames are separated by silence of at least 3.5 character times, and a gap over 1.5 character times inside a frame makes it invalid. A character is 11 bits, so at 9600 baud $3.5 \times 11 / 9600 \approx 4.01$ ms. Above 19200 baud the serial line specification recommends fixed values of 750 µs and 1.75 ms.

## Modbus TCP

A 7-byte header (transaction identifier, protocol identifier 0, length, unit identifier) precedes the function code. There is no Modbus CRC.

## Pitfalls

- Off-by-one addressing: documentation that says register 40001 normally means holding register address 0 on the wire. Check the device manual.
- Word order of 32-bit values spread over two registers is device-specific.
- Appending the CRC high byte first.
- Releasing the RS-485 driver enable before the last stop bit has left the shift register, which truncates the frame.
- Detecting frame gaps with a coarse millisecond tick.
- Modbus has no authentication or encryption. Never expose it to an untrusted network.

## Related

- [[rs-485]]
- [[crc]]
- [[uart]]
- [[packet-framing-strategies]]
- [[acknowledgement-and-retry]]
