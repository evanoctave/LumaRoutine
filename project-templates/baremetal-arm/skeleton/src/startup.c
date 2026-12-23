/* Reset path: the core loads SP from vector 0 and PC from vector 1. Reset_Handler then makes
 * the C environment true (.data copied, .bss zeroed) before calling main(). */
#include <stdint.h>

#include "semihost.h"

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);

void Reset_Handler(void);
void Default_Handler(void);

/* Define a function with one of these names anywhere to replace the weak default. */
#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void) WEAK_DEFAULT;
void HardFault_Handler(void) WEAK_DEFAULT;
void MemManage_Handler(void) WEAK_DEFAULT;
void BusFault_Handler(void) WEAK_DEFAULT;
void UsageFault_Handler(void) WEAK_DEFAULT;
void SVC_Handler(void) WEAK_DEFAULT;
void DebugMon_Handler(void) WEAK_DEFAULT;
void PendSV_Handler(void) WEAK_DEFAULT;
void SysTick_Handler(void) WEAK_DEFAULT;

typedef void (*vector_t)(void);

#define IRQ8                                                                                       \
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,           \
        Default_Handler, Default_Handler, Default_Handler

/* 16 core entries, then 32 external interrupts. Before enabling an interrupt, give it a named
 * handler in its slot; the numbering is in the application note for your board or chip. */
extern const vector_t g_vectors[16 + 32];
__attribute__((section(".isr_vector"), used)) const vector_t g_vectors[16 + 32] = {
    (vector_t)(uintptr_t)&_estack, /* initial stack pointer, not a function */
    Reset_Handler,
    NMI_Handler,
    HardFault_Handler,
    MemManage_Handler,
    BusFault_Handler,
    UsageFault_Handler,
    0,
    0,
    0,
    0,
    SVC_Handler,
    DebugMon_Handler,
    0,
    PendSV_Handler,
    SysTick_Handler,
    IRQ8,
    IRQ8,
    IRQ8,
    IRQ8,
};

void Reset_Handler(void) {
    const uint32_t *src = &_sidata;
    // cppcheck-suppress comparePointers
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }
    // cppcheck-suppress comparePointers
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0u;
    }
    semihost_exit(main());
    for (;;) {
    }
}

/* An unhandled exception ends an emulator run with status 70 instead of hanging it. */
void Default_Handler(void) {
    semihost_write0("unhandled exception\n");
    semihost_exit(70);
    for (;;) {
    }
}
