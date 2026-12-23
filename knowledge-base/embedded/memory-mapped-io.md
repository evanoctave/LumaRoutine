---
id: kb-memory-mapped-io
title: "Memory-mapped I/O"
type: note
domain: embedded
tags: [embedded, registers]
difficulty: 2
status: draft
prerequisites: [kb-volatile-keyword]
next: [kb-register-access-patterns, kb-gpio-modes]
verified: false
updated: 2026-12-23
aliases: [MMIO]
sources: [tb-4-03-memory-mapped-io-and-registers]
---

# Memory-mapped I/O

Memory-mapped input/output (MMIO) means peripheral registers occupy addresses in the same address space as memory, so an ordinary load or store instruction reads or commands hardware. A register is not a variable: reading or writing it can have side effects, and its value can change without your code touching it.

## Essentials

A register address is the peripheral's base address plus an offset from the reference manual. On the STM32F446 (values from the CMSIS header `stm32f446xx.h` and reference manual RM0390), GPIOA (general-purpose input/output port A) starts at `0x40020000`:

| Offset | Register | Purpose |
|---|---|---|
| `0x00` | `MODER` | pin mode |
| `0x10` | `IDR` | input data |
| `0x14` | `ODR` | output data |
| `0x18` | `BSRR` | atomic bit set/reset |

```c
#include <stdint.h>

#define REG32(addr) (*(volatile uint32_t *)(uintptr_t)(addr))
#define EXAMPLE_GPIOA_IDR REG32(0x40020000u + 0x10u)

uint32_t read_port_a(void)
{
    return EXAMPLE_GPIOA_IDR;
}
```

The `volatile` qualifier makes the compiler perform every access you wrote, in order relative to other `volatile` accesses. In real firmware use the CMSIS (Common Microcontroller Software Interface Standard) device structures such as `GPIOA->IDR` instead of hand-typed addresses.

Most STM32 peripherals are clock-gated after reset. Enable the clock first (for GPIOA, bit `RCC_AHB1ENR_GPIOAEN` in the reset and clock control block).

## Pitfalls

- Omitting `volatile`: a polling loop can be optimised into a single read and an endless loop.
- Touching a peripheral whose clock is off: writes are lost and reads typically return zero.
- Assuming `volatile` gives atomicity or orders ordinary memory accesses. It does neither.
- Using the wrong access width. Some registers require a particular width, and a wider access can have extra effects (on several STM32 families the SPI data register width decides how many frames are queued).
- Writing a peripheral then immediately depending on the effect (for example clearing an interrupt flag as the last instruction of a handler). Buffered writes may not have landed; read the register back or use a `DSB` (data synchronisation barrier).

## Related

- [[register-access-patterns]]
- [[volatile-keyword]]
- [[memory-map-cortex-m]]
- [[atomic-operations-and-barriers]]
- [[sheet-stm32f446-memory-map-and-peripherals]]
