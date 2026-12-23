/* asm/bug_missing_volatile.c -- DELIBERATELY WRONG register access, compiled to assembly only
 * (`make asm`), never linked into anything that runs.
 *
 * Each *_broken function is the same C as its *_ok twin with one difference: the pointed-to
 * type lacks `volatile`. Compare the generated code at -O2.
 */
#include <stdint.h>

#define USART2_SR_ADDR 0x40004400u /* USART2_BASE + offset of SR in stm32f446xx.h */
#define GPIOA_ODR_ADDR 0x40020014u /* GPIOA_BASE + offset of ODR */
#define USART_SR_TXE   (1u << 7)

/* 1. A polling loop: wait until hardware sets TXE. */
void wait_txe_broken(void)
{
    uint32_t *sr = (uint32_t *)USART2_SR_ADDR; /* BUG: not volatile */
    while ((*sr & USART_SR_TXE) == 0u) {
    }
}

void wait_txe_ok(void)
{
    volatile uint32_t *sr = (volatile uint32_t *)USART2_SR_ADDR;
    while ((*sr & USART_SR_TXE) == 0u) {
    }
}

/* 2. A pulse: two writes to the same register. */
void pulse_broken(void)
{
    uint32_t *odr = (uint32_t *)GPIOA_ODR_ADDR; /* BUG: not volatile */
    *odr = 1u << 5;
    *odr = 0u;
}

void pulse_ok(void)
{
    volatile uint32_t *odr = (volatile uint32_t *)GPIOA_ODR_ADDR;
    *odr = 1u << 5;
    *odr = 0u;
}

/* 3. A read done only for its side effect (for example reading DR to drop a byte). */
void dummy_read_broken(void)
{
    uint32_t *dr = (uint32_t *)(USART2_SR_ADDR + 4u); /* BUG: not volatile */
    (void)*dr;
}

void dummy_read_ok(void)
{
    volatile uint32_t *dr = (volatile uint32_t *)(USART2_SR_ADDR + 4u);
    (void)*dr;
}
