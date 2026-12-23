/* Polling console on USART2 — the USART wired to the ST-LINK virtual COM port on a
 * NUCLEO-F446RE (PA2 = TX, PA3 = RX, alternate function 7).
 *
 * Register addresses and bit names are the ones in third_party/cmsis/device-stm32f4/stm32f446xx.h
 * (USART2 base 0x40004400; SR @ +0x00, DR @ +0x04, BRR @ +0x08, CR1 @ +0x0C). They are spelled
 * out here instead of including the 1 MB vendor header so a beginner can see every address.
 *
 * QEMU: run with `-serial null -serial stdio` so that the SECOND serial port (USART2) is the
 * terminal. QEMU 8.2 does not model RCC, GPIO alternate functions or the baud-rate divider:
 * those writes are accepted and ignored, which is why the same code runs in both worlds.
 */
#ifndef ENGOS_UART_CONSOLE_H
#define ENGOS_UART_CONSOLE_H

#include <stdint.h>

#define REG32(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB1ENR   REG32(0x40023830u)
#define RCC_APB1ENR   REG32(0x40023840u)
#define GPIOA_MODER   REG32(0x40020000u)
#define GPIOA_AFRL    REG32(0x40020020u)
#define USART2_SR     REG32(0x40004400u)
#define USART2_DR     REG32(0x40004404u)
#define USART2_BRR    REG32(0x40004408u)
#define USART2_CR1    REG32(0x4000440Cu)

#define RCC_AHB1ENR_GPIOAEN  (1u << 0)
#define RCC_APB1ENR_USART2EN (1u << 17)
#define USART_SR_RXNE        (1u << 5)
#define USART_SR_TXE         (1u << 7)
#define USART_CR1_RE         (1u << 2)
#define USART_CR1_TE         (1u << 3)
#define USART_CR1_UE         (1u << 13)

/* 115200 baud from the 16 MHz HSI reset clock (APB1 prescaler 1, oversampling by 16):
 * USARTDIV = 16e6 / (16 * 115200) = 8.6806 -> mantissa 8, fraction round(0.6806*16) = 11
 * BRR = (8 << 4) | 11 = 0x8B  (actual baud 115107, error -0.08 %). */
static inline void console_init(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC_APB1ENR |= RCC_APB1ENR_USART2EN;
    /* PA2, PA3 -> alternate function mode (MODER = 0b10), AF7 = USART2 */
    GPIOA_MODER = (GPIOA_MODER & ~((3u << 4) | (3u << 6))) | (2u << 4) | (2u << 6);
    GPIOA_AFRL  = (GPIOA_AFRL  & ~((0xFu << 8) | (0xFu << 12))) | (7u << 8) | (7u << 12);
    USART2_BRR = 0x8Bu;
    USART2_CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

static inline void console_putc(char c)
{
    while ((USART2_SR & USART_SR_TXE) == 0u) { }   /* wait until the transmit data register is empty */
    USART2_DR = (uint32_t)(unsigned char)c;
}

static inline void console_puts(const char *s)
{
    while (*s != '\0') {
        if (*s == '\n') { console_putc('\r'); }
        console_putc(*s++);
    }
}

static inline void console_put_hex32(uint32_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    console_puts("0x");
    for (int shift = 28; shift >= 0; shift -= 4) {
        console_putc(digits[(v >> (unsigned)shift) & 0xFu]);
    }
}

static inline void console_put_u32(uint32_t v)
{
    char buf[11];
    int i = 0;
    do { buf[i++] = (char)('0' + (v % 10u)); v /= 10u; } while (v != 0u);
    while (i > 0) { console_putc(buf[--i]); }
}

#endif /* ENGOS_UART_CONSOLE_H */
