---
id: kb-spi-modes
title: "SPI modes (CPOL and CPHA)"
type: note
domain: embedded
tags: [spi, timing]
difficulty: 2
status: draft
prerequisites: [spi]
next: []
verified: false
updated: 2026-12-23
aliases: [CPOL, CPHA, SPI mode 0]
sources: [tb-4-11-spi]
---

# SPI modes (CPOL and CPHA)

An SPI (Serial Peripheral Interface) mode is the pair of settings that fixes the clock's idle level (CPOL, clock polarity) and which clock edge samples data (CPHA, clock phase). Controller and peripheral must match.

| Mode | CPOL | CPHA | SCK idles | Data sampled on | Data changes on |
|---|---|---|---|---|---|
| 0 | 0 | 0 | low | rising | falling |
| 1 | 0 | 1 | low | falling | rising |
| 2 | 1 | 0 | high | falling | rising |
| 3 | 1 | 1 | high | rising | falling |

CPHA = 0 means sample on the first edge of each clock cycle; CPHA = 1 means sample on the second. With CPHA = 0 the first data bit must already be valid before the first edge, so it is put out when chip select falls.

```
mode 0:  SCK  ___/‾‾\__/‾‾\__      sample at ^
                 ^     ^
mode 3:  SCK  ‾‾‾\__/‾‾\__/‾‾      sample at ^
                    ^     ^
```

Modes 0 and 3 both sample on the rising edge, which is why many devices accept either.

## Reading a datasheet

Look at the timing diagram, not only the text: find the SCK level while CS changes (CPOL), then the edge in the middle of each data-valid window (that is the sampling edge). On STM32 the two bits are `CPOL` and `CPHA` in `SPI_CR1`.

## Pitfalls

- Assuming the data sheet uses the same mode numbering. Some state only CPOL and CPHA, and some vendors name the phase bit with the opposite sense.
- Setting the logic analyzer decoder to the wrong mode and then "debugging" correct hardware.
- Changing CPOL while a peripheral is selected: the idle-level jump looks like a clock edge. Configure first, then assert CS.
- Sharing one bus between devices with different modes without reconfiguring between transfers.

## Related

- [[spi]]
- [[logic-analyzer-basics]]
- [[setup-and-hold-time]]
- [[procedure-debug-spi-bus]]
- [[reading-datasheets]]
