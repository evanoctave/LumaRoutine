---
id: third-party-readme
title: Third-party sources
type: doc
domain: meta
tags: [third-party, licences]
updated: 2026-12-22
---

# Third-party sources

Nothing in this directory was written for Engineering OS. Each item keeps its own licence.

| Path | What | Version | Licence | Vendored? |
|---|---|---|---|---|
| `cmsis/core/` | Arm CMSIS-Core headers (`core_cm4.h`, `core_cm3.h`, `core_cm0plus.h`, `cmsis_gcc.h`, …) from `ARM-software/CMSIS_5` | tag 5.9.0 | Apache-2.0 (`cmsis/core/LICENSE.txt`) | yes |
| `cmsis/device-stm32f4/` | ST device headers `stm32f446xx.h`, `stm32f405xx.h`, `stm32f4xx.h`, `system_stm32f4xx.h` from `STMicroelectronics/cmsis_device_f4` | tag v2.6.10 | Apache-2.0 (`cmsis/device-stm32f4/LICENSE.md`) | yes |
| `freertos-kernel/` | FreeRTOS kernel from `FreeRTOS/FreeRTOS-Kernel` | tag V11.1.0 | MIT | **no** — run `scripts/fetch_third_party.sh` |

Why the CMSIS headers are vendored: they are the authoritative, machine-checkable list of every
STM32F446 register address and bit name. When a chapter or lab names a register, it is checked
against these files. Reading them is also a skill worth practising:

```bash
grep -n "USART_CR1_" third_party/cmsis/device-stm32f4/stm32f446xx.h | head -40
```
