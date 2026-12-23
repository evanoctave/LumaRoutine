/* NUCLEO-F446RE user button (B1 on PC13, pressed = low) through EXTI line 13.
 * COMPILED ONLY. QEMU cannot produce a pin edge and this has not been run on a board. */
#include "board.h"

static volatile uint32_t g_presses;

void EXTI15_10_IRQHandler(void)          /* shared by EXTI lines 10..15 */
{
    if (EXTI->PR & EXTI_PR_PR13) {
        EXTI->PR = EXTI_PR_PR13;         /* write 1 to clear; never `|=` on this register */
        g_presses++;                     /* mechanical bounce gives several edges per press */
    }
}

int main(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;                  /* read back: let the clock enable take effect */

    GPIOC->MODER &= ~GPIO_MODER_MODER13; /* input */

    SYSCFG->EXTICR[3] = (SYSCFG->EXTICR[3] & ~SYSCFG_EXTICR4_EXTI13)
                        | SYSCFG_EXTICR4_EXTI13_PC;
    EXTI->FTSR |= EXTI_FTSR_TR13;        /* falling edge = press */
    EXTI->RTSR &= ~EXTI_RTSR_TR13;
    EXTI->PR = EXTI_PR_PR13;             /* discard anything stale */
    EXTI->IMR |= EXTI_IMR_MR13;          /* peripheral enable */

    NVIC_SetPriority(EXTI15_10_IRQn, 10u);
    NVIC_EnableIRQ(EXTI15_10_IRQn);      /* NVIC enable */

    for (;;) {
        __WFI();
    }
}
