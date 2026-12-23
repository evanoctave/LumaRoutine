/* A small single-pin GPIO driver for STM32F4. See gpio_drv.h for the contract. */
#include "gpio_drv.h"

/* Replace the `width`-bit field at bit `shift` of *reg with `value`, leaving other bits alone.
 * One read and one write of the register: NOT atomic. Configuration happens at start-up, before
 * interrupts that touch the same port are enabled, which is why this is acceptable here. */
static void field_write(volatile uint32_t *reg, unsigned shift, uint32_t width_mask, uint32_t value)
{
    uint32_t v = *reg;
    v &= ~(width_mask << shift);
    v |= (value & width_mask) << shift;
    *reg = v;
}

gpio_status_t gpio_clock_enable(volatile uint32_t *rcc_ahb1enr, unsigned port_index)
{
    if (rcc_ahb1enr == NULL || port_index > 7u) {
        return GPIO_ERR_ARG;
    }
    *rcc_ahb1enr |= RCC_AHB1ENR_GPIOEN(port_index);
    /* The enable takes a couple of bus clock cycles to reach the peripheral. Reading the
     * register back costs exactly such a bus cycle or two and cannot be optimised away
     * (volatile), so the next statement can safely touch the port. */
    (void)*rcc_ahb1enr;
    return GPIO_OK;
}

gpio_status_t gpio_init(gpio_pin_t pin, const gpio_config_t *cfg)
{
    if (pin.port == NULL || cfg == NULL || pin.pin > 15u) {
        return GPIO_ERR_ARG;
    }
    if ((unsigned)cfg->mode > 3u || (unsigned)cfg->otype > 1u || (unsigned)cfg->speed > 3u ||
        (unsigned)cfg->pull > 2u || cfg->alternate > 15u) {
        return GPIO_ERR_ARG;
    }

    const unsigned n = pin.pin;
    gpio_regs_t *const p = pin.port;

    field_write(&p->OSPEEDR, 2u * n, 0x3u, (uint32_t)cfg->speed);
    field_write(&p->OTYPER, n, 0x1u, (uint32_t)cfg->otype);
    field_write(&p->PUPDR, 2u * n, 0x3u, (uint32_t)cfg->pull);
    if (cfg->mode == GPIO_MODE_ALTERNATE) {
        /* AFR[0] holds pins 0..7, AFR[1] pins 8..15; four bits per pin. */
        field_write(&p->AFR[n >> 3], 4u * (n & 7u), 0xFu, cfg->alternate);
    }
    field_write(&p->MODER, 2u * n, 0x3u, (uint32_t)cfg->mode);   /* last: the pin changes role here */
    return GPIO_OK;
}

void gpio_write(gpio_pin_t pin, bool level)
{
    /* One store. No read, so nothing can slip in between a read and a write. */
    pin.port->BSRR = level ? GPIO_BSRR_SET(pin.pin) : GPIO_BSRR_RESET(pin.pin);
}

bool gpio_read(gpio_pin_t pin)
{
    return ((pin.port->IDR >> pin.pin) & 1u) != 0u;
}

void gpio_toggle(gpio_pin_t pin)
{
    const uint32_t bit = 1u << pin.pin;
    const uint32_t odr = pin.port->ODR;
    /* Latch high -> write the reset half; latch low -> write the set half. Only this pin's bit
     * is ever written, so an interrupt changing ANOTHER pin between the read and the write
     * loses nothing. */
    pin.port->BSRR = ((odr & bit) << 16) | (~odr & bit);
}
