---
id: kb-spi
title: "SPI (Serial Peripheral Interface)"
type: note
domain: embedded
tags: [spi, serial, protocols]
difficulty: 2
status: draft
prerequisites: [gpio-modes]
next: [spi-modes]
verified: false
updated: 2026-12-23
aliases: [SPI]
sources: [tb-4-11-spi]
---

# SPI (Serial Peripheral Interface)

SPI (Serial Peripheral Interface) is a synchronous, full-duplex bus: one controller generates the clock and selects one peripheral with a dedicated chip-select line, and one bit moves in each direction per clock. It is a de facto convention with no single governing standard, so the device datasheet defines mode, bit order, word size, maximum clock and command format.

## Signals

| Signal | Other names | Driven by |
|---|---|---|
| SCK | SCLK, CLK | controller |
| MOSI | COPI, SDO of controller | controller |
| MISO | CIPO, SDI of controller | selected peripheral |
| CS | SS, NSS; usually active low | controller, one per peripheral |

## A transfer is an exchange

```
CS   ‾‾\______________________________________/‾‾
SCK  ______/‾\_/‾\_/‾\_/‾\_/‾\_/‾\_/‾\_/‾\_____
MOSI -----< 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 >----     (mode 0, MSB first)
MISO -----< 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 >----
```

To read, the controller must still transmit: it clocks out dummy bytes. A typical register read is command byte out (ignore the input), then dummy out and data in.

Throughput is at most $f_{SCK}/8$ bytes per second. There is no acknowledgement: a missing device reads as all ones or all zeros depending on how MISO floats or is pulled.

## Pitfalls

- Wrong [[spi-modes|mode]]: data appears shifted by one bit or is intermittently wrong.
- Raising CS when the transmit buffer is empty rather than when the last bit has been clocked. On STM32F4 wait for `TXE` set and then `BSY` clear in `SPI_SR`.
- Not reading received bytes during write-only transfers, leaving an overrun (`OVR`) and stale data for the next read.
- A peripheral that keeps driving MISO when deselected (some level shifters and modules do).
- Long jumper wires at several MHz: ringing creates extra clock edges. Lower the clock and shorten the ground return.
- On STM32F4 controller mode with software chip select, forgetting `SSM` and `SSI` causes a mode fault (`MODF`).

## Related

- [[spi-modes]]
- [[i2c]]
- [[dma]]
- [[signal-integrity-basics]]
- [[procedure-debug-spi-bus]]
