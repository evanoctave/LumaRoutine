/* Register descriptions: RM0390 (STM32F446 reference manual), chapters RCC, GPIO and USART.
 * Alternate function numbers: the STM32F446 datasheet. */
#include "example_led_uart.h"

#include "stm32f4xx.h"

static void gpioa_clock_enable(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    (void)RCC->AHB1ENR; /* read back: the clock is running before the first GPIO access */
}

void example_led_init(void) {
    gpioa_clock_enable();
    GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODER5_Msk) | GPIO_MODER_MODER5_0;
}

void example_led_write(bool on) {
    /* BSRR sets or resets one pin in a single write, without a read-modify-write of ODR. */
    GPIOA->BSRR = on ? GPIO_BSRR_BS5 : GPIO_BSRR_BR5;
}

void example_uart_init(uint32_t pclk_hz, uint32_t baud) {
    gpioa_clock_enable();
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    (void)RCC->APB1ENR;

    GPIOA->AFR[0] = (GPIOA->AFR[0] & ~GPIO_AFRL_AFSEL2_Msk) | (7u << GPIO_AFRL_AFSEL2_Pos);
    GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODER2_Msk) | GPIO_MODER_MODER2_1;

    USART2->BRR = (pclk_hz + baud / 2u) / baud; /* oversampling by 16, rounded */
    USART2->CR1 = USART_CR1_UE | USART_CR1_TE;  /* 8N1 */
}

void example_uart_write_char(char c) {
    while ((USART2->SR & USART_SR_TXE) == 0u) {
    }
    USART2->DR = (uint32_t)(unsigned char)c;
}
