---
id: kb-one-wire
title: "1-Wire bus"
type: note
domain: embedded
tags: [one-wire, serial, sensors]
difficulty: 2
status: draft
prerequisites: [open-drain-vs-push-pull]
next: []
verified: false
updated: 2026-12-23
aliases: [1-Wire, OneWire, DS18B20 bus]
sources: [tb-4-04-gpio, tb-4-06-timers-and-pwm]
---

# 1-Wire bus

1-Wire (originally Dallas Semiconductor, now Analog Devices) is a half-duplex bus on a single open-drain data line plus ground, where one controller times every bit by pulling the line low for a short or long interval. A device can optionally be powered from the data line ("parasite power").

## Standard-speed timing (typical of the DS18B20 datasheet)

| Operation | Controller action | Timing |
|---|---|---|
| Reset | drive low, then release | low at least 480 µs |
| Presence | device pulls low | starts 15 to 60 µs after release, lasts 60 to 240 µs |
| Write 1 | short low pulse | 1 to 15 µs low |
| Write 0 | long low pulse | 60 to 120 µs low |
| Read | pull low at least 1 µs, release, sample | sample within 15 µs of the falling edge |

Each bit slot lasts at least 60 µs, with at least 1 µs of recovery between slots. Bytes are sent least significant bit first. A 4.7 kΩ pull-up is the DS18B20 datasheet's typical value.

## Addressing

Every device holds a unique 64-bit ROM code: 8-bit family code (`0x28` for DS18B20), 48-bit serial number, 8-bit CRC (cyclic redundancy check). A transaction is reset, ROM command (for example Skip ROM `0xCC`, Match ROM `0x55`, Search ROM `0xF0`), then a device function command.

The CRC is CRC-8/MAXIM, polynomial $x^8+x^5+x^4+1$, processed least significant bit first; see [[sheet-crc-parameters]].

## Pitfalls

- Delays that interrupts can stretch: a "write 1" held low too long becomes a 0. Protect only the short timing-critical part of each slot ([[critical-sections]]).
- Using Skip ROM with more than one device when reading: all answer at once.
- Reading a DS18B20 before conversion finishes (up to 750 ms at 12-bit resolution).
- Parasite power without the strong pull-up it needs during conversion.
- Not checking the CRC, so a disconnected sensor is reported as a temperature.

## Related

- [[open-drain-vs-push-pull]]
- [[crc]]
- [[critical-sections]]
- [[timers-and-counters]]
- [[sheet-serial-protocol-comparison]]
