/* Worked example: USART2 receive interrupt -> SPSC ring -> line assembly in the main loop. */
#include "board.h"
#include "ring.h"

static ring_t g_rx;                                  /* producer: ISR, consumer: main */
static volatile uint32_t g_irqs, g_dropped, g_overruns;

void USART2_IRQHandler(void)
{
    uint32_t sr = USART2->SR;                        /* SR first ... */
    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        uint8_t byte = (uint8_t)USART2->DR;          /* ... then DR: clears RXNE and ORE */
        if (sr & USART_SR_ORE) {
            g_overruns++;
        }
        if (!ring_push(&g_rx, byte)) {
            g_dropped++;                             /* never wait inside an ISR */
        }
    }
    g_irqs++;
}

static void uart_rx_start(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;            /* ignored by QEMU */
    USART2->BRR = 0x8Bu;                             /* 115200 at 16 MHz; ignored by QEMU */
    NVIC_SetPriority(USART2_IRQn, 5u);               /* 1. priority */
    NVIC_EnableIRQ(USART2_IRQn);                     /* 2. NVIC enable */
    USART2->CR1 = USART_CR1_UE | USART_CR1_RE | USART_CR1_RXNEIE;  /* 3. peripheral enable */
}                                                    /* 4. PRIMASK is 0 since reset */

int main(void)
{
    char line[32];
    uint32_t len = 0, lines = 0;

    uart_rx_start();
    while (lines < 3u) {
        uint8_t byte = 0;
        /* Test-and-sleep must be atomic against the ISR, otherwise a byte that arrives
         * between the test and WFI leaves us asleep. WFI still wakes with PRIMASK set. */
        __disable_irq();
        bool got = ring_pop(&g_rx, &byte);
        if (!got) {
            __WFI();
        }
        __enable_irq();
        __ISB();                                     /* take the pending interrupt now */
        if (!got) {
            continue;
        }
        if (byte == '\n') {
            line[len] = '\0';
            put_str("line "); put_u32(++lines); put_str(": \""); put_str(line); put_str("\"\n");
            len = 0;
        } else if (len < sizeof line - 1u) {
            line[len++] = (char)byte;
        }
    }
    show_u32("interrupts taken : ", g_irqs);
    show_u32("bytes dropped    : ", g_dropped);
    show_u32("overruns         : ", g_overruns);
    return (g_dropped == 0u) ? 0 : 1;
}
