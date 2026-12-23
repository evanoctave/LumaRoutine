/* Minimal Cortex-M4 startup for STM32F4 (real board or QEMU netduinoplus2 / olimex-stm32-h405).
 *
 * What happens between reset and main():
 *   1. The core loads MSP from vector[0] and PC from vector[1] (Reset_Handler).
 *   2. Reset_Handler copies .data from flash to RAM, zeroes .bss, then calls main().
 *   3. If main() returns we report its value through semihosting (QEMU exits with that status)
 *      and then park the core.
 *
 * Only the 16 core exception vectors plus the first 82 peripheral IRQs are provided. Every
 * handler is a weak alias of Default_Handler: define a function with the same name in your
 * code to override it (that is how a vector gets "installed" on Cortex-M: the linker does it).
 */
#include <stdint.h>
#include "semihost.h"

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_ALIAS __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void)        WEAK_ALIAS;
void HardFault_Handler(void)  WEAK_ALIAS;
void MemManage_Handler(void)  WEAK_ALIAS;
void BusFault_Handler(void)   WEAK_ALIAS;
void UsageFault_Handler(void) WEAK_ALIAS;
void SVC_Handler(void)        WEAK_ALIAS;
void DebugMon_Handler(void)   WEAK_ALIAS;
void PendSV_Handler(void)     WEAK_ALIAS;
void SysTick_Handler(void)    WEAK_ALIAS;
/* Peripheral IRQs used by the labs (numbers from stm32f446xx.h / stm32f405xx.h IRQn_Type). */
void EXTI0_IRQHandler(void)     WEAK_ALIAS;   /* IRQ 6  */
void TIM2_IRQHandler(void)      WEAK_ALIAS;   /* IRQ 28 */
void TIM3_IRQHandler(void)      WEAK_ALIAS;   /* IRQ 29 */
void TIM4_IRQHandler(void)      WEAK_ALIAS;   /* IRQ 30 */
void USART1_IRQHandler(void)    WEAK_ALIAS;   /* IRQ 37 */
void USART2_IRQHandler(void)    WEAK_ALIAS;   /* IRQ 38 */
void EXTI15_10_IRQHandler(void) WEAK_ALIAS;   /* IRQ 40 */
void TIM5_IRQHandler(void)      WEAK_ALIAS;   /* IRQ 50 */

typedef void (*vector_t)(void);

__attribute__((section(".isr_vector"), used))
const vector_t g_vectors[16 + 82] = {
    (vector_t)(uintptr_t)&_estack,   /*  0: initial MSP (not a function; the core just loads it) */
    Reset_Handler,                   /*  1 */
    NMI_Handler,                     /*  2 */
    HardFault_Handler,               /*  3 */
    MemManage_Handler,               /*  4 */
    BusFault_Handler,                /*  5 */
    UsageFault_Handler,              /*  6 */
    0, 0, 0, 0,                      /*  7-10 reserved */
    SVC_Handler,                     /* 11 */
    DebugMon_Handler,                /* 12 */
    0,                               /* 13 reserved */
    PendSV_Handler,                  /* 14 */
    SysTick_Handler,                 /* 15 */
    [16 + 6]  = EXTI0_IRQHandler,
    [16 + 28] = TIM2_IRQHandler,
    [16 + 29] = TIM3_IRQHandler,
    [16 + 30] = TIM4_IRQHandler,
    [16 + 37] = USART1_IRQHandler,
    [16 + 38] = USART2_IRQHandler,
    [16 + 40] = EXTI15_10_IRQHandler,
    [16 + 50] = TIM5_IRQHandler,
};

void Reset_Handler(void)
{
    /* Copy initialised data from its load address (flash) to its run address (RAM). */
    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata; ) {
        *dst++ = *src++;
    }
    /* C requires objects with static storage duration and no initialiser to start as zero. */
    for (uint32_t *dst = &_sbss; dst < &_ebss; ) {
        *dst++ = 0u;
    }
    int rc = main();
    semihost_exit(rc);
    for (;;) { }
}

/* An exception nobody handles ends up here. Under QEMU we make the failure visible and
 * terminate with a non-zero status so automated tests fail fast instead of hanging. */
void Default_Handler(void)
{
    semihost_write0("\n[startup] unhandled exception -> Default_Handler\n");
    semihost_exit(70);
    for (;;) { }
}
