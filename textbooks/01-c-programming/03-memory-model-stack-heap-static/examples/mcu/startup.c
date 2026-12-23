/*
 * startup.c - everything that happens between reset and main() on a bare-metal Cortex-M.
 *
 * On a hosted system the kernel's program loader and the C runtime (crt0/crt1) do this
 * work invisibly. Here there is no loader: the image sits in flash, RAM holds garbage, and
 * the C language's promises ("statics with an initialiser have that value, the others are
 * zero") become true only because this file makes them true.
 *
 * Built for QEMU `-M lm3s6965evb`. Not run on physical hardware.
 */
#include "demo.h"

int main(void);
void Reset_Handler(void);
void Default_Handler(void);
void HardFault_Handler(void);

/* Cortex-M vector table. The core itself loads SP from word 0 and PC from word 1 at reset,
 * which is why a reset handler can be an ordinary C function with a stack frame. Word 0 is
 * a data address and the rest are code addresses, hence a struct rather than one array. */
struct vector_table {
    uint32_t *initial_sp;
    void (*handler[15])(void);
};

__attribute__((section(".isr_vector"), used))
static const struct vector_table vector_table = {
    _estack, /* 0: initial main stack pointer */
    {
        Reset_Handler,     /* 1: reset */
        Default_Handler,   /* 2: NMI */
        HardFault_Handler, /* 3: HardFault */
        Default_Handler,   /* 4: MemManage */
        Default_Handler,   /* 5: BusFault */
        Default_Handler,   /* 6: UsageFault */
        0, 0, 0, 0,        /* 7-10: reserved */
        Default_Handler,   /* 11: SVCall */
        Default_Handler,   /* 12: DebugMonitor */
        0,                 /* 13: reserved */
        Default_Handler,   /* 14: PendSV */
        Default_Handler,   /* 15: SysTick */
    },
};

/* Fill the unused part of the stack with a known pattern so that the deepest point ever
 * reached can be found later (see stack_high_water() in main.c). Everything from _sstack
 * up to the current stack pointer is unused right now. noinline: the stack pointer must be
 * read inside this function's own, already allocated frame. */
__attribute__((noinline)) static void stack_paint(void)
{
    uint32_t *sp;
    uint32_t *p;

    __asm__ volatile("mov %0, sp" : "=r"(sp));
    for (p = _sstack; p < sp; p++) {
        *p = STACK_PAINT;
    }
}

void Reset_Handler(void)
{
    const uint32_t *src = _sidata;
    uint32_t *dst;

    for (dst = _sdata; dst < _edata;) { /* 1. copy .data: flash (LMA) -> RAM (VMA) */
        *dst++ = *src++;
    }
    for (dst = _sbss; dst < _ebss;) { /* 2. zero .bss */
        *dst++ = 0u;
    }
    stack_paint(); /* 3. (optional) paint the stack for later measurement */

    (void)main(); /* 4. only now do C objects have their promised values */
    demo_exit();
}

void Default_Handler(void)
{
    for (;;) {
    }
}
