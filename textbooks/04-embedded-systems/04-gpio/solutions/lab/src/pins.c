/* Reference solution of lab task A. See NOTES.md for the reasoning behind the write order. */
#include "pins.h"

#include "mmio.h"

/* STM32F446 addresses and offsets (RM0390 memory map; stm32f446xx.h GPIOA_BASE, RCC_BASE). */
#define GPIOA_BASE     0x40020000u
#define GPIO_STRIDE    0x400u
#define RCC_AHB1ENR    0x40023830u
#define N_PORTS        8u

#define OFF_MODER      0x00u
#define OFF_OTYPER     0x04u
#define OFF_OSPEEDR    0x08u
#define OFF_PUPDR      0x0Cu
#define OFF_IDR        0x10u
#define OFF_ODR        0x14u
#define OFF_BSRR       0x18u
#define OFF_AFRL       0x20u

static uintptr_t reg_addr(char port, uint32_t offset)
{
    return (uintptr_t)(GPIOA_BASE + (uint32_t)(port - 'A') * GPIO_STRIDE + offset);
}

static void field_write(uintptr_t addr, unsigned shift, uint32_t mask, uint32_t value)
{
    uint32_t v = mmio_read32(addr);
    v &= ~(mask << shift);
    v |= (value & mask) << shift;
    mmio_write32(addr, v);
}

static bool row_in_range(const pin_desc_t *d)
{
    if (d->port < 'A' || d->port >= (char)('A' + N_PORTS) || d->pin > 15u) {
        return false;
    }
    if ((unsigned)d->mode > (unsigned)PIN_ANALOG || (unsigned)d->otype > (unsigned)PIN_OPEN_DRAIN ||
        (unsigned)d->speed > (unsigned)PIN_SPEED_HIGH || (unsigned)d->pull > (unsigned)PIN_PULL_DOWN) {
        return false;
    }
    return (d->mode != PIN_ALTERNATE) || (d->alternate <= 15u);
}

pins_status_t pins_apply(const pin_desc_t *table, size_t count)
{
    if (count == 0u) {
        return PINS_OK;
    }
    if (table == NULL) {
        return PINS_ERR_ARG;
    }

    /* Pass 1 (R1): look at everything, touch nothing. */
    uint16_t seen[N_PORTS] = { 0 };
    uint32_t clocks = 0u;
    for (size_t i = 0u; i < count; i++) {
        if (!row_in_range(&table[i])) {
            return PINS_ERR_ARG;
        }
        const unsigned port = (unsigned)(table[i].port - 'A');
        const uint16_t bit = (uint16_t)(1u << table[i].pin);
        if ((seen[port] & bit) != 0u) {
            return PINS_ERR_DUPLICATE;
        }
        seen[port] |= bit;
        clocks |= 1u << port;
    }

    /* Pass 2 (R2, R3): clocks for exactly the ports used, other enable bits untouched. */
    mmio_write32(RCC_AHB1ENR, mmio_read32(RCC_AHB1ENR) | clocks);
    (void)mmio_read32(RCC_AHB1ENR);     /* the enable needs a couple of bus cycles to take effect */

    /* Pass 3 (R4..R7): per pin, everything that shapes the pad first, the mode last. */
    for (size_t i = 0u; i < count; i++) {
        const pin_desc_t *d = &table[i];
        const unsigned n = d->pin;

        if (d->mode == PIN_OUTPUT) {
            /* The latch can be written while the pin is still an input. */
            mmio_write32(reg_addr(d->port, OFF_BSRR), d->initial_high ? (1u << n) : (1u << (n + 16u)));
        }
        field_write(reg_addr(d->port, OFF_OTYPER), n, 0x1u, (uint32_t)d->otype);
        field_write(reg_addr(d->port, OFF_OSPEEDR), 2u * n, 0x3u, (uint32_t)d->speed);
        field_write(reg_addr(d->port, OFF_PUPDR), 2u * n, 0x3u, (uint32_t)d->pull);
        if (d->mode == PIN_ALTERNATE) {
            field_write(reg_addr(d->port, OFF_AFRL + 4u * (n >> 3)), 4u * (n & 7u), 0xFu, d->alternate);
        }
        field_write(reg_addr(d->port, OFF_MODER), 2u * n, 0x3u, (uint32_t)d->mode);
    }
    return PINS_OK;
}

void pin_set(char port, uint8_t pin, bool high)
{
    mmio_write32(reg_addr(port, OFF_BSRR), high ? (1u << pin) : (1u << (pin + 16u)));
}

void pin_toggle(char port, uint8_t pin)
{
    const uint32_t bit = 1u << pin;
    const uint32_t odr = mmio_read32(reg_addr(port, OFF_ODR));
    mmio_write32(reg_addr(port, OFF_BSRR), ((odr & bit) << 16) | (~odr & bit));
}

bool pin_get(char port, uint8_t pin)
{
    return ((mmio_read32(reg_addr(port, OFF_IDR)) >> pin) & 1u) != 0u;
}
