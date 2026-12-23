#include "motor.h"

/* GPIOB output data register (STM32F405/F446: GPIOB base 0x40020400, ODR at +0x14).
 * QEMU accepts and discards the writes. */
#define GPIOB_ODR (*(volatile uint32_t *)0x40020414u)

static const uint8_t COILS[4] = { 0x3u, 0x6u, 0xCu, 0x9u };

void motor_apply(uint32_t phase)
{
    GPIOB_ODR = (GPIOB_ODR & ~0xFu) | COILS[phase & 3u];
}

void motor_release(void)
{
    GPIOB_ODR &= ~0xFu;
}
