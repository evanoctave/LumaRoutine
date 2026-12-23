/*
 * Vector table and reset code for Cortex-M3.
 * Table layout: "Armv7-M Architecture Reference Manual", exception model.
 */
#include <stdint.h>

#include "board.h"

/* Defined by the linker script; only their addresses are meaningful. */
/* NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;

int main(void);
void Reset_Handler(void);
/* Provided by the FreeRTOS port, renamed in FreeRTOSConfig.h. */
void SVC_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);

static void Default_Handler(void) {
    board_panic("unexpected exception");
}

void Reset_Handler(void) {
    const uint32_t *src = &_sidata;

    /* The symbols mark the ends of one region, which the C object model cannot express. */
    /* cppcheck-suppress comparePointers */
    for (uint32_t *dst = &_sdata; dst < &_edata; dst++) {
        *dst = *src++;
    }
    /* cppcheck-suppress comparePointers */
    for (uint32_t *dst = &_sbss; dst < &_ebss; dst++) {
        *dst = 0U;
    }
    (void)main();
    board_panic("main returned");
}

/* Read by the hardware, not by C code. */
struct vector_table {
    /* cppcheck-suppress unusedStructMember */
    const uint32_t *initial_stack;
    /* cppcheck-suppress unusedStructMember */
    void (*handler[15])(void);
};

/* Only the core exceptions. No peripheral interrupt is enabled; extend this table before
 * enabling one, or the CPU will jump through whatever follows it. */
__attribute__((section(".isr_vector"), used)) static const struct vector_table vectors = {
    &_estack,
    {
        Reset_Handler,
        Default_Handler, /* NMI */
        Default_Handler, /* HardFault */
        Default_Handler, /* MemManage */
        Default_Handler, /* BusFault */
        Default_Handler, /* UsageFault */
        0,
        0,
        0,
        0, /* reserved */
        SVC_Handler,
        Default_Handler, /* DebugMonitor */
        0,               /* reserved */
        PendSV_Handler,
        SysTick_Handler,
    },
};
