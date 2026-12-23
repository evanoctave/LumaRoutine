/* startup.c - SOLUTION to exercise 8: paint the stack before main() so its use can be measured.
 * Vector table reduced to the 16 system entries (no device interrupt is enabled here). */
#include <stdint.h>
#include "semihost.h"
#include "stack_check.h"

extern uint32_t _estack, _sstack, _sidata, _sdata, _edata, _sbss, _ebss;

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

typedef void (*vector_t)(void);

__attribute__((section(".isr_vector"), used))
const vector_t g_vectors[16] = {
    (vector_t)(uintptr_t)&_estack, Reset_Handler, NMI_Handler, HardFault_Handler,
    MemManage_Handler, BusFault_Handler, UsageFault_Handler, 0,
    0, 0, 0, SVC_Handler,
    DebugMon_Handler, 0, PendSV_Handler, SysTick_Handler,
};

void Reset_Handler(void)
{
    /* Paint from the bottom of the stack region up to just below our own frame. We are running
     * ON this stack: everything at or above the current stack pointer is live and must not be
     * touched. __builtin_frame_address(0) is inside this function's frame; the 32-byte margin
     * keeps clear of anything the compiler put below it. */
    uint32_t *limit = (uint32_t *)((uintptr_t)__builtin_frame_address(0) - 32u);
    for (uint32_t *p = &_sstack; p < limit; p++) {
        *p = STACK_PAINT;
    }

    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; ) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss; ) {
        *dst++ = 0u;
    }
    semihost_exit(main());
    for (;;) { }
}

/* Deepest stack use so far, in bytes: scan upwards from the bottom until the paint ends. A word
 * that the program happened to write as STACK_PAINT would be miscounted as unused; the pattern
 * is chosen to make that unlikely, not impossible. */
uint32_t stack_high_water(void)
{
    const uint32_t *p = &_sstack;
    while (p < &_estack && *p == STACK_PAINT) {
        p++;
    }
    return (uint32_t)((uintptr_t)&_estack - (uintptr_t)p);
}

uint32_t stack_size(void)
{
    return (uint32_t)((uintptr_t)&_estack - (uintptr_t)&_sstack);
}

void Default_Handler(void)
{
    semihost_write0("\n[startup] unexpected exception -> Default_Handler\n");
    semihost_exit(70);
    for (;;) { }
}
