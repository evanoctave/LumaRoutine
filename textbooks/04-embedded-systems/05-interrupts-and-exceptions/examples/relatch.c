/* A level-style source: while USART2 RXNE stays set and RXNEIE is on, the request remains.
 * The handler DELIBERATELY ignores the data register for its first four entries. */
#include "board.h"

static volatile uint32_t g_entries;
static volatile uint32_t g_byte;

void USART2_IRQHandler(void)
{
    if (++g_entries >= 5u) {
        g_byte = USART2->DR;                  /* reading DR clears RXNE */
        USART2->CR1 &= ~USART_CR1_RXNEIE;     /* one byte is enough for the demo */
    }
    /* first four entries: return with the source still asserted */
}

int main(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;     /* ignored by QEMU, required on silicon */
    USART2->CR1 = USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE;
    NVIC_EnableIRQ(USART2_IRQn);

    while (g_byte == 0u) { }                  /* QEMU only: bytes arrive from stdin */

    show_u32("bytes sent by the host : ", 1u);
    show_u32("handler entries        : ", g_entries);
    show_hex("byte finally read      : ", g_byte);
    return (g_entries == 5u && g_byte == (uint32_t)'Z') ? 0 : 1;
}
