/* startup.c - REFERENCE SOLUTION for the chapter lab. Try the lab before you read this.
 *
 * Cortex-M3 startup for the LM3S6965 (QEMU lm3s6965evb): vector table with the 16 system
 * exceptions and device interrupts 0..7, weak default handlers, .data copy and .bss clear.
 */
#include <stdint.h>
#include "lab.h"

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;   /* from lab.ld */

int  main(void);
void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))

void NMI_Handler(void)        WEAK_DEFAULT;
void HardFault_Handler(void)  WEAK_DEFAULT;
void MemManage_Handler(void)  WEAK_DEFAULT;
void BusFault_Handler(void)   WEAK_DEFAULT;
void UsageFault_Handler(void) WEAK_DEFAULT;
void SVC_Handler(void)        WEAK_DEFAULT;
void DebugMon_Handler(void)   WEAK_DEFAULT;
void PendSV_Handler(void)     WEAK_DEFAULT;
void SysTick_Handler(void)    WEAK_DEFAULT;
void UART0_IRQHandler(void)   WEAK_DEFAULT;     /* IRQ 5 on the machine QEMU models */

typedef void (*vector_t)(void);

/* Entry n of the table serves exception number n; device interrupt k is exception 16 + k.
 * The test pends IRQ 7 and expects Default_Handler, so the table must reach at least 16 + 7.
 * A shorter table would make the core read whatever follows it in flash as a handler address. */
__attribute__((section(".isr_vector"), used))
const vector_t g_vectors[16 + 8] = {
    (vector_t)(uintptr_t)&_estack,      /*  0 initial MSP */
    Reset_Handler,                      /*  1 */
    NMI_Handler,                        /*  2 */
    HardFault_Handler,                  /*  3 */
    MemManage_Handler,                  /*  4 */
    BusFault_Handler,                   /*  5 */
    UsageFault_Handler,                 /*  6 */
    0, 0, 0, 0,                         /*  7-10 reserved */
    SVC_Handler,                        /* 11 */
    DebugMon_Handler,                   /* 12 */
    0,                                  /* 13 reserved */
    PendSV_Handler,                     /* 14 */
    SysTick_Handler,                    /* 15 */
    Default_Handler,                    /* 16  IRQ 0 */
    Default_Handler,                    /* 17  IRQ 1 */
    Default_Handler,                    /* 18  IRQ 2 */
    Default_Handler,                    /* 19  IRQ 3 */
    Default_Handler,                    /* 20  IRQ 4 */
    UART0_IRQHandler,                   /* 21  IRQ 5 */
    Default_Handler,                    /* 22  IRQ 6 */
    Default_Handler,                    /* 23  IRQ 7 */
};

void Reset_Handler(void)
{
    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; ) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss; ) {
        *dst++ = 0u;
    }
    (void)main();
    for (;;) { }                        /* main() of this lab never returns */
}

void Default_Handler(void)
{
    lab_unhandled();
    for (;;) { }
}
