---
id: kb-startup-code
title: "Startup code"
type: note
domain: toolchain
tags: [toolchain, startup, cortex-m, boot]
difficulty: 3
status: draft
prerequisites: [kb-linker-scripts]
next: [kb-newlib-and-syscalls]
verified: false
updated: 2026-12-23
aliases: ["reset handler", "crt0", "C runtime startup"]
sources: [tb-4-02-bare-metal-programming-and-startup]
---

# Startup code

Startup code is what runs between reset and `main`: it makes the memory promises of C true. On a Cortex-M the hardware loads the initial stack pointer from the first word of the vector table and the reset handler address from the second (see PM0214, the STM32 Cortex-M4 programming manual).

Order of work in the reset handler:

1. Enable the floating-point unit if the code uses it (`SCB->CPACR`, coprocessors 10 and 11).
2. Copy `.data` from flash to RAM.
3. Zero `.bss`.
4. Set up clocks if needed early (vendor `SystemInit`).
5. Run C++ and `constructor` initialisers (`__libc_init_array` with newlib).
6. Call `main`, and trap if it returns.

```c
#include <stdint.h>

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss; /* linker script */
int main(void);

void Reset_Handler(void)
{
    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; )
        *dst++ = *src++;
    for (uint32_t *dst = &_sbss; dst < &_ebss; )
        *dst++ = 0;
    (void)main();
    for (;;) { }
}

__attribute__((section(".isr_vector"), used))
static const uintptr_t vectors[2] = {
    (uintptr_t)&_estack, (uintptr_t)Reset_Handler,
};
```

A real table continues with every system exception and device interrupt, in the order given by the reference manual (RM0390 for STM32F446).

## Pitfalls

- Using a global before step 2 or 3 is done: it holds whatever was in RAM.
- Compiling with hard-float flags and not enabling the FPU: the first floating-point instruction raises a UsageFault that escalates to HardFault by default.
- The optimiser may turn these loops into `memcpy`/`memset` calls, which fails under `-nostdlib`. Use `-ffreestanding -fno-tree-loop-distribute-patterns` with GCC.
- Skipping `__libc_init_array` in C++: global constructors silently never run.
- After a bootloader jump, the vector table offset register `SCB->VTOR` must point at the application's table.

## Related

- [[linker-scripts]]
- [[sections-text-data-bss]]
- [[cortex-m-exception-model]]
- [[static-initialization-order]]
- [[bootloaders]]
- [[reset-sources]]
