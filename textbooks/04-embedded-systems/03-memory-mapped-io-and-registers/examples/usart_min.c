/* usart_min.c -- see usart_min.h. Compiled unchanged for the target (QEMU) and for the host. */
#include "usart_min.h"

#include "reg_io.h"

void usart_min_clock_on(RCC_TypeDef *rcc)
{
    reg_set_bits(&rcc->APB1ENR, RCC_APB1ENR_USART2EN);
    /* Dummy read: one more bus transaction on the same register before anyone touches the
     * peripheral. The value is not needed; reg_read() takes a pointer to volatile, so the
     * compiler may not drop the access. */
    (void)reg_read(&rcc->APB1ENR);
}

void usart_min_start(USART_TypeDef *u, uint32_t brr)
{
    reg_write(&u->BRR, brr);
    reg_set_bits(&u->CR1, USART_CR1_UE | USART_CR1_TE);
}

void usart_min_set_stop_bits(USART_TypeDef *u, enum usart_min_stop stop)
{
    /* Clear the whole field, then OR in the new value: one read and one write. */
    reg_modify(&u->CR2, USART_CR2_STOP, REG_FIELD_PREP(USART_CR2_STOP, stop));
}

enum usart_min_stop usart_min_get_stop_bits(const USART_TypeDef *u)
{
    return (enum usart_min_stop)REG_FIELD_GET(USART_CR2_STOP, reg_read(&u->CR2));
}

void usart_min_clear_tc(USART_TypeDef *u)
{
    reg_clear_flags_w0(&u->SR, USART_SR_TC);
}

bool usart_min_putc(USART_TypeDef *u, char c, uint32_t max_polls)
{
    for (uint32_t i = 0u; i < max_polls; i++) {
        if ((reg_read(&u->SR) & USART_SR_TXE) != 0u) {
            reg_write(&u->DR, (uint32_t)(unsigned char)c);
            return true;
        }
    }
    return false;
}
