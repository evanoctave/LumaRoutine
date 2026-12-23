/**
 * @file startup.c
 * @brief Smallest possible Cortex-M startup: vector table, .data copy, .bss clear, main().
 *
 * Startup code is the subject of chapter 4.02; here it only exists so that the heap demo
 * can run. Read sbrk.c and main.c first.
 */
#include "semihost.h"

#include <stdint.h>

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);
void Reset_Handler(void);
void Fault_Handler(void);

void Reset_Handler(void)
{
    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; dst++) {
        *dst = *src++; /* initial values of globals live in flash */
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss; dst++) {
        *dst = 0u;
    }
    (void)main();
    sh_exit();
}

void Fault_Handler(void)
{
    sh_puts("\n*** fault exception: the program touched memory it must not ***\n");
    sh_exit();
}

/* What the core reads from the start of flash after reset: the initial stack pointer, the
 * reset vector, then the system exception vectors. A struct gives each entry its true type,
 * so no object-pointer/function-pointer casts are needed. */
struct vector_table {
    const uint32_t *initial_sp;
    void (*handler[6])(void);
};

__attribute__((section(".isr_vector"), used))
static const struct vector_table vector_table = {
    &_estack,
    {
        Reset_Handler,
        Fault_Handler, /* NMI */
        Fault_Handler, /* HardFault */
        Fault_Handler, /* MemManage */
        Fault_Handler, /* BusFault */
        Fault_Handler, /* UsageFault */
    },
};
