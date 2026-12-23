---
id: fw-common-qemu-stm32f4
title: QEMU STM32F4 bare-metal kit
type: doc
domain: embedded
tags: [qemu, stm32f4, bare-metal, startup, linker-script, semihosting]
verified: "example-hello built with arm-none-eabi-gcc 13.2.1 and run under QEMU 8.2.2 (-M netduinoplus2): prints over USART2, counts SysTick interrupts, exits 0. Not run on a physical board."
updated: 2026-12-22
---

# QEMU STM32F4 bare-metal kit

The smallest possible, fully visible bare-metal environment for a Cortex-M4 STM32F4: a linker
script, a C startup file, a polling USART2 console and semihosting helpers. Every firmware lab,
textbook example and firmware debugging challenge that needs to *run* without a board copies or
includes these files.

| File | What it is |
|---|---|
| `stm32f4_qemu.ld` | Linker script: 512 KiB flash @ `0x08000000`, 128 KiB RAM @ `0x20000000` — fits both the STM32F446RE and QEMU's STM32F405 model |
| `startup.c` | Vector table (weak handlers), `Reset_Handler` (`.data` copy, `.bss` zero, `main`), `Default_Handler` |
| `semihost.h` | `semihost_write0()`, `semihost_exit(code)` — lets `make test` get an exit status out of firmware |
| `uart_console.h` | Polling console on USART2 (the Nucleo virtual COM port): `console_init/putc/puts/put_hex32/put_u32` |
| `qemu.mk` | Build + run rules: `make`, `make run`, `make test`, `make size`, `make gdb-server` |
| `example-hello/` | 40-line demo: USART2 print + SysTick interrupt + exit status |

## Use it

```bash
cd example-hello
make test          # builds, runs under QEMU, exit status = main()'s return value
make gdb-server    # QEMU halted, waiting on tcp::3333
# in another terminal:
gdb-multiarch build/hello.elf -ex 'target remote :3333' -ex 'break main' -ex 'continue'
```

In your own directory:

```make
TARGET := myfw
SRCS   := main.c drivers.c
KIT    := ../../common/qemu-stm32f4      # path to this directory
include $(KIT)/qemu.mk
```

Self-contained units (debugging challenges) should **copy** these files instead of referencing
them, so a challenge still works when its directory is copied elsewhere.

## What QEMU 8.2 models on `netduinoplus2` (STM32F405) — and what it does not

Observed with QEMU 8.2.2 unless marked otherwise. Check on your version before relying on it.

| Works | Notes |
|---|---|
| Cortex-M4 core, NVIC, SysTick, PendSV, SVC, fault exceptions | Good enough for context-switch and fault-handling work |
| USART1…USART6 data register, `SR.TXE`/`SR.RXNE`, RXNE interrupt | `-serial` options map in order: first → USART1, second → USART2 |
| TIM2…TIM5 up-counting with update interrupt | PWM pins are not observable |
| ADC1…ADC3, SPI1…SPI3 register models | Minimal; no attached devices by default |
| Semihosting (`-semihosting-config enable=on,target=native`) | Used for exit status |

| Not modelled | Consequence |
|---|---|
| **RCC** (reads return 0, writes are ignored) | **Never busy-wait on an RCC ready flag** (`RCC_CR_HSERDY`, `PLLRDY`) without a timeout — it hangs forever under QEMU. Guard clock setup with a timeout or `#ifndef QEMU`. |
| GPIO ports | Writes are accepted and discarded: an LED toggle "works" but nothing can observe it. Test logic through a UART line or a RAM variable instead. |
| Baud-rate divider | Any `BRR` value "works". A wrong-baud bug cannot be demonstrated in QEMU — use a host model. |
| Flash programming, option bytes, watchdogs (IWDG/WWDG), DMA, CAN, USB, I2C | Use host-side register mocks for these topics and say so. |
| Real timing | Simulated time is not wall time. Never assert on wall-clock durations. |

Differences from the real NUCLEO-F446RE: the F405 model has a different flash size and a few
different peripherals, but GPIO/USART/TIM/SysTick/NVIC register layouts are the same F4 family
layouts found in `third_party/cmsis/device-stm32f4/`. On the real board the reset clock is the
16 MHz HSI, which is what `uart_console.h` assumes for `BRR`.

## Honest status

* Verified: everything in the table headed "Works" that the example exercises (USART2 TX,
  SysTick IRQ, semihosting exit).
* Not verified: any behaviour on physical hardware. When the Nucleo arrives, flash
  `example-hello` built with `-DNO_SEMIHOSTING` (a `BKPT` without a debugger attached becomes a
  HardFault) and compare.
