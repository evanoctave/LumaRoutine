/* Lab task A: table-driven pin configuration. Requirements R1..R9 are in ../lab.md.
 *
 * Rules: register access ONLY through mmio_read32()/mmio_write32() with real STM32F446 bus
 * addresses. Look the addresses and field layouts up yourself (RM0390 GPIO and RCC chapters, or
 * third_party/cmsis/device-stm32f4/stm32f446xx.h) and write them down here as named constants.
 */
#include "pins.h"

#include "mmio.h"

pins_status_t pins_apply(const pin_desc_t *table, size_t count)
{
    /* TODO(lab): validate the WHOLE table first (R1), then enable clocks (R2, R3), then program
     * each pin in an order that never produces a wrong level on the pad (R4..R7). */
    (void)table;
    (void)count;
    return PINS_OK;
}

void pin_set(char port, uint8_t pin, bool high)
{
    /* TODO(lab): R8 */
    (void)port;
    (void)pin;
    (void)high;
}

void pin_toggle(char port, uint8_t pin)
{
    /* TODO(lab): R8 */
    (void)port;
    (void)pin;
}

bool pin_get(char port, uint8_t pin)
{
    /* TODO(lab): R9 */
    (void)port;
    (void)pin;
    (void)mmio_read32;   /* remove once you call it */
    return false;
}
