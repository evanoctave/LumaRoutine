/* Host-side model of one STM32F4 GPIO port. See gpio_fake.h for what it does and does not model. */
#include "gpio_fake.h"

#include <string.h>

/* What the MCU side does to one pad. */
typedef enum { MCU_RELEASED, MCU_DRIVES_LOW, MCU_DRIVES_HIGH } mcu_drive_t;

static mcu_drive_t mcu_drive(const fake_gpio_t *f, unsigned pin)
{
    const uint32_t mode = (f->regs.MODER >> (2u * pin)) & 0x3u;
    if (mode != GPIO_MODER_OUTPUT) {
        return MCU_RELEASED;                 /* input, analog, or a peripheral this model ignores */
    }
    const int latch = (int)((f->regs.ODR >> pin) & 1u);
    const int open_drain = (int)((f->regs.OTYPER >> pin) & 1u);
    if (latch == 0) {
        return MCU_DRIVES_LOW;               /* N-MOS on, in both output types */
    }
    return open_drain ? MCU_RELEASED         /* open-drain "high" = both transistors off */
                      : MCU_DRIVES_HIGH;     /* push-pull high = P-MOS on */
}

void fake_gpio_reset(fake_gpio_t *f, char port_letter)
{
    memset(f, 0, sizeof *f);
    if (port_letter == 'A') {                /* PA13/PA14/PA15 start as the debug port */
        f->regs.MODER   = 0xA8000000u;
        f->regs.OSPEEDR = 0x0C000000u;
        f->regs.PUPDR   = 0x64000000u;
    } else if (port_letter == 'B') {         /* PB3/PB4 start as JTAG pins */
        f->regs.MODER   = 0x00000280u;
        f->regs.OSPEEDR = 0x000000C0u;
        f->regs.PUPDR   = 0x00000100u;
    }
}

void fake_gpio_drive(fake_gpio_t *f, unsigned pin, int level)
{
    const uint16_t bit = (uint16_t)(1u << pin);
    f->ext_mask |= bit;
    f->ext_level = level ? (uint16_t)(f->ext_level | bit) : (uint16_t)(f->ext_level & (uint16_t)~bit);
}

void fake_gpio_release(fake_gpio_t *f, unsigned pin)
{
    f->ext_mask &= (uint16_t)~(1u << pin);
}

uint16_t fake_gpio_pad_levels(const fake_gpio_t *f)
{
    uint16_t levels = 0u;
    for (unsigned pin = 0u; pin < 16u; pin++) {
        const uint16_t bit = (uint16_t)(1u << pin);
        const uint32_t pull = (f->regs.PUPDR >> (2u * pin)) & 0x3u;
        int level;
        switch (mcu_drive(f, pin)) {
        case MCU_DRIVES_HIGH: level = 1; break;
        case MCU_DRIVES_LOW:  level = 0; break;
        default:
            if ((f->ext_mask & bit) != 0u) {          /* a hard external driver beats a weak pull */
                level = (f->ext_level & bit) != 0u;
            } else if (pull == GPIO_PUPDR_UP) {
                level = 1;
            } else if (pull == GPIO_PUPDR_DOWN) {
                level = 0;
            } else {
                level = (f->float_level & bit) != 0u; /* floating: whatever the noise says */
            }
            break;
        }
        if (level) {
            levels |= bit;
        }
    }
    return levels;
}

uint16_t fake_gpio_contention(const fake_gpio_t *f)
{
    uint16_t fights = 0u;
    for (unsigned pin = 0u; pin < 16u; pin++) {
        const uint16_t bit = (uint16_t)(1u << pin);
        if ((f->ext_mask & bit) == 0u) {
            continue;
        }
        const int ext_high = (f->ext_level & bit) != 0u;
        const mcu_drive_t d = mcu_drive(f, pin);
        if ((d == MCU_DRIVES_HIGH && !ext_high) || (d == MCU_DRIVES_LOW && ext_high)) {
            fights |= bit;
        }
    }
    return fights;
}

void fake_gpio_settle(fake_gpio_t *f)
{
    const uint32_t bsrr = f->regs.BSRR;
    const uint32_t set = bsrr & 0xFFFFu;
    const uint32_t reset = bsrr >> 16;
    uint32_t odr = f->regs.ODR;
    odr = (odr & ~reset) | set;              /* applying set last gives it priority */
    f->regs.ODR = odr & 0xFFFFu;             /* upper half of ODR is reserved */
    f->regs.BSRR = 0u;                       /* write-only register: reads back as zero */

    /* The Schmitt trigger is switched off in analog mode, so those pins read as 0. */
    uint16_t idr = fake_gpio_pad_levels(f);
    for (unsigned pin = 0u; pin < 16u; pin++) {
        if (((f->regs.MODER >> (2u * pin)) & 0x3u) == GPIO_MODER_ANALOG) {
            idr &= (uint16_t)~(1u << pin);
        }
    }
    f->regs.IDR = idr;
}
