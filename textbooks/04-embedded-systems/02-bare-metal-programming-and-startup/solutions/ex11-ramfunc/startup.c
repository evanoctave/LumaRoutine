/* startup.c - SOLUTION to exercise 11: copy .ramfunc as well as .data, then zero .bss.
 * Vector table reduced to the 16 system entries (no device interrupt is enabled here). */
#include <stdint.h>
#include "semihost.h"

extern uint32_t _estack, _siramfunc, _sramfunc, _eramfunc;
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;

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

static void copy_words(uint32_t *dst, const uint32_t *end, const uint32_t *src)
{
    while (dst < end) {
        *dst++ = *src++;
    }
}

void Reset_Handler(void)
{
    copy_words(&_sramfunc, &_eramfunc, &_siramfunc);
    copy_words(&_sdata, &_edata, &_sidata);
    for (uint32_t *dst = &_sbss; dst < &_ebss; ) {
        *dst++ = 0u;
    }
    /* The new instructions were written as data. DSB completes those writes and ISB discards
     * anything already fetched, before the first call into the copied code. */
    __asm__ volatile ("dsb\n\tisb" ::: "memory");
    semihost_exit(main());
    for (;;) { }
}

void Default_Handler(void)
{
    semihost_write0("\n[startup] unexpected exception -> Default_Handler\n");
    semihost_exit(70);
    for (;;) { }
}
