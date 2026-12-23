---
id: kb-dma
title: "DMA"
type: note
domain: embedded
tags: [embedded, dma]
difficulty: 3
status: draft
prerequisites: [kb-interrupts-vs-polling]
next: [kb-double-buffering]
verified: false
updated: 2026-12-23
aliases: [direct memory access]
sources: [tb-4-08-dma]
---

# DMA

Direct memory access (DMA) is a hardware engine that copies data between peripherals and memory without the processor executing each transfer. You give it a source, a destination and a count; it reports when it is half or fully done.

## Essentials

STM32F446 (RM0390): two controllers, eight streams each, with a fixed request mapping table that says which stream and channel serve which peripheral. Only DMA2 does memory-to-memory transfers. The item counter `NDTR` is 16-bit.

Choose: direction, item width on each side, memory and peripheral address increment, normal or circular mode, priority, interrupts.

Circular mode with half-transfer and transfer-complete interrupts gives continuous streaming:

```
buffer [ first half | second half ]
DMA writes first  -> half-transfer IRQ    -> CPU processes first half
DMA writes second -> transfer-complete IRQ -> CPU processes second half
```

(IRQ is interrupt request.) Processing one half must finish before the DMA refills it:

$$t_{process} < \frac{N/2}{f_{items}}$$

For 512 samples at 48 kHz each half lasts 5.33 ms.

For variable-length serial reception, combine circular DMA with the UART (universal asynchronous receiver-transmitter) idle-line interrupt and compute the write position as `N - NDTR`.

## Pitfalls

- Giving DMA a local array and returning from the function while the transfer is running.
- Modifying a transmit buffer before transfer complete.
- Width or increment mismatch: every other byte lost, or one location overwritten repeatedly.
- Reconfiguring a stream without clearing its enable bit and waiting for it to read 0, and without clearing old flags.
- Ignoring transfer-error flags.
- Buffers in memory the controller cannot reach (core-coupled memory on the STM32F405), or stale data caches on Cortex-M7.
- Treating "DMA complete" on UART transmit as "last bit left the wire"; wait for the transmission-complete flag before disabling a driver.

## Related

- [[interrupts-vs-polling]]
- [[double-buffering]]
- [[ring-buffer]]
- [[adc-basics]]
- [[uart]]
- [[spi]]
- [[cache-basics]]
