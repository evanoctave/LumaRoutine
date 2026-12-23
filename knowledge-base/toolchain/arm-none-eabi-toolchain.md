---
id: kb-arm-none-eabi-toolchain
title: "The arm-none-eabi toolchain"
type: note
domain: toolchain
tags: [toolchain, arm, cortex-m, gcc]
difficulty: 2
status: draft
prerequisites: [kb-cross-compilation]
next: [kb-linker-scripts]
verified: false
updated: 2026-12-23
aliases: ["Arm GNU Toolchain", "arm-none-eabi-gcc"]
sources: [tb-4-02-bare-metal-programming-and-startup, tb-4-19-stm32-development]
---

# The arm-none-eabi toolchain

`arm-none-eabi-gcc` and its companions build bare-metal firmware for 32-bit Arm: no operating system (`none`), using the Arm embedded ABI (`eabi`). It includes `as`, `ld`, `objcopy`, `size`, `nm`, `objdump` and usually the newlib C library. Debugging uses `arm-none-eabi-gdb` or a distribution's `gdb-multiarch`.

Flags for an STM32F446 (Cortex-M4 with single-precision floating-point unit, FPU):

```sh
CPU="-mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16"
arm-none-eabi-gcc $CPU -std=c11 -Og -g3 -Wall -Wextra \
    -ffunction-sections -fdata-sections -DSTM32F446xx -c main.c -o main.o
arm-none-eabi-gcc $CPU -T stm32f446re.ld -nostartfiles \
    --specs=nano.specs --specs=nosys.specs \
    -Wl,--gc-sections -Wl,-Map=app.map main.o startup.o -o app.elf
```

| Option | Meaning |
|---|---|
| `-mfloat-abi=soft` | no FPU instructions, floats passed in core registers |
| `-mfloat-abi=softfp` | FPU instructions, soft calling convention |
| `-mfloat-abi=hard` | FPU instructions, floats passed in FPU registers |
| `--specs=nano.specs` | link the smaller newlib-nano |
| `--specs=nosys.specs` | stub system calls |
| `-nostartfiles` | use your own startup, not the toolchain's `crt0` |

`-DSTM32F446xx` selects the device in the CMSIS (Arm's Cortex Microcontroller Software Interface Standard) header `stm32f4xx.h`.

```sh
arm-none-eabi-gcc $CPU -print-multi-directory   # which prebuilt libraries are used
arm-none-eabi-gcc $CPU -print-libgcc-file-name
```

## Pitfalls

- Mixing `hard` with `soft`/`softfp` objects fails at link: "uses VFP register arguments".
- Omitting `-mcpu`/`-mthumb` on the **link** line selects libraries for the wrong core.
- Using `double` on a single-precision FPU calls software routines. Write `1.0f`.
- A Cortex-M3 has no FPU: use `-mcpu=cortex-m3` with no hard-float options.
- Distribution packages differ in whether newlib is included (`stdio.h: No such file or directory` means it is not).

## Related

- [[cross-compilation]]
- [[thumb-instruction-set]]
- [[floating-point-units]]
- [[newlib-and-syscalls]]
- [[openocd-and-debug-probes]]
- [[aapcs-calling-convention]]
