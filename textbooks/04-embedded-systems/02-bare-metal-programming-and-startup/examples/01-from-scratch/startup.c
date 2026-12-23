/* startup.c - everything that runs between reset and main(), in C.
 *
 * Written for the chapter's worked example (not a copy of the repository kit): it provides the
 * complete STM32F446 vector table (16 system exceptions + 97 device interrupts), a SystemInit
 * hook, and the C runtime initialisation that an operating system's loader would otherwise do.
 */
#include <stdint.h>
#include "semihost.h"                       /* from the kit: semihost_write0(), semihost_exit() */

/* Symbols defined by minimal.ld. They are ADDRESSES, not variables: the linker gives each one a
 * value and no storage. Declaring them as uint32_t objects lets us take `&_sdata`; reading
 * `_sdata` itself would read whatever happens to be stored at that address. */
extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;

int  main(void);
void Reset_Handler(void);
void Default_Handler(void);
void SystemInit(void);

/* weak  : a definition with the same name in any other object file replaces this one.
 * alias : this name is a second label on Default_Handler's code; it costs no flash. */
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

/* The STM32F446 has device interrupts 0..96 (FMPI2C1_ER_IRQn = 96 in stm32f446xx.h), so the
 * table needs 16 + 97 = 113 entries. This example uses no device interrupt, so every device slot
 * holds Default_Handler; a real project names each one as a weak alias, as the kit does. */
#define D8 Default_Handler, Default_Handler, Default_Handler, Default_Handler, \
           Default_Handler, Default_Handler, Default_Handler, Default_Handler

/* section(".isr_vector"): the compiler would put a const array in .rodata, somewhere in the
 *                         middle of flash. The linker script places .isr_vector first.
 * used                  : do not let the COMPILER drop an object nothing refers to. (KEEP in the
 *                         linker script does the same job against the LINKER's --gc-sections.) */
__attribute__((section(".isr_vector"), used))
const vector_t g_vectors[16 + 97] = {
    (vector_t)(uintptr_t)&_estack,  /*  0  initial main stack pointer - data, not code           */
    Reset_Handler,                  /*  1  reset: the linker stores the address with bit 0 set   */
    NMI_Handler,                    /*  2                                                        */
    HardFault_Handler,              /*  3                                                        */
    MemManage_Handler,              /*  4                                                        */
    BusFault_Handler,               /*  5                                                        */
    UsageFault_Handler,             /*  6                                                        */
    0, 0, 0, 0,                     /*  7-10  reserved                                           */
    SVC_Handler,                    /* 11                                                        */
    DebugMon_Handler,               /* 12                                                        */
    0,                              /* 13  reserved                                              */
    PendSV_Handler,                 /* 14                                                        */
    SysTick_Handler,                /* 15                                                        */
    D8, D8, D8, D8, D8, D8, D8, D8, /* 16..79   IRQ 0..63                                        */
    D8, D8, D8, D8,                 /* 80..111  IRQ 64..95                                       */
    Default_Handler                 /* 112      IRQ 96                                           */
};

/* System Control Block registers (addresses from core_cm4.h: SCB_BASE 0xE000ED00). */
#define SCB_VTOR  (*(volatile uint32_t *)0xE000ED08u)   /* Vector Table Offset Register */

/* Hardware setup that must happen before any C code that depends on it. On a real product this
 * is where the clock tree and flash wait states are configured (see the STM32 chapter); here it
 * only tells the core where the vector table is, which makes the image independent of the
 * boot-time alias of flash at address 0. Weak, so an application can supply its own.
 * RULE: SystemInit runs BEFORE .data/.bss are initialised - it must not use static variables. */
__attribute__((weak)) void SystemInit(void)
{
    SCB_VTOR = (uint32_t)(uintptr_t)g_vectors;
}

/* Entered from reset in Thread mode, privileged, on the main stack, interrupts enabled (PRIMASK
 * = 0) but with every device interrupt disabled in the NVIC. The core has already loaded SP from
 * vector 0, which is the only reason this can be an ordinary C function. */
void Reset_Handler(void)
{
    SystemInit();

    /* 1. .data: copy initial values from their load address (flash) to their run address (RAM). */
    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; ) {
        *dst++ = *src++;
    }

    /* 2. .bss: C guarantees that static objects without an initialiser start as zero. Nothing
     *    else will do this for us; RAM holds arbitrary values after power-on. */
    for (uint32_t *dst = &_sbss; dst < &_ebss; ) {
        *dst++ = 0u;
    }

    /* 3. Hand over to the application. There is no caller to return to, so a returning main()
     *    is turned into an emulator exit status (no effect with -DNO_SEMIHOSTING) and a parked
     *    core. */
    int rc = main();
    semihost_exit(rc);
    for (;;) { }
}

/* Any exception without its own handler lands here. Exiting with a distinctive status makes an
 * unexpected fault fail `make test` immediately instead of hanging until the timeout. */
void Default_Handler(void)
{
    semihost_write0("\n[startup] unexpected exception -> Default_Handler\n");
    semihost_exit(70);
    for (;;) { }
}
