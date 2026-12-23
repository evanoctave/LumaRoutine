/* The chapter's GPIO driver cross-compiled for Cortex-M4 and executed under QEMU.
 *
 * QEMU 8.2's netduinoplus2 machine does not model the GPIO ports or RCC: writes to them are
 * discarded and reads return 0. So this program does two separate things and says which is which:
 *
 *   Part 1  runs the driver against a register block in RAM and checks the values it computed.
 *           This is a real pass/fail test of the Thumb-2 build of the driver.
 *   Part 2  runs the same driver against the real GPIOA address and prints what reads back.
 *           Under QEMU that is 0; the value expected on silicon is printed next to it and has
 *           NOT been confirmed on a physical board.
 */
#include <stdint.h>

#include "gpio_drv.h"
#include "uart_console.h"

static const gpio_config_t k_led = {
    .mode = GPIO_MODE_OUTPUT, .otype = GPIO_OTYPE_PUSH_PULL, .speed = GPIO_SPEED_LOW,
    .pull = GPIO_PULL_NONE, .alternate = 0u
};

static int failures;

static void check(const char *name, uint32_t got, uint32_t want)
{
    console_puts("  ");
    console_puts(name);
    console_puts(" = ");
    console_put_hex32(got);
    if (got == want) {
        console_puts("  ok\n");
    } else {
        console_puts("  MISMATCH, expected ");
        console_put_hex32(want);
        console_puts("\n");
        failures++;
    }
}

static void show(const char *name, uint32_t got, uint32_t on_silicon)
{
    console_puts("  ");
    console_puts(name);
    console_puts(" reads ");
    console_put_hex32(got);
    console_puts("   (expected on silicon: ");
    console_put_hex32(on_silicon);
    console_puts(")\n");
}

int main(void)
{
    console_init();          /* USART2 on PA2/PA3: itself a GPIO alternate-function setup */

    console_puts("part 1: driver against a RAM register block\n");
    static gpio_regs_t ram_port;
    ram_port.MODER = 0xA8000000u;                 /* GPIOA reset value */
    const gpio_pin_t fake_pa5 = { &ram_port, 5u };
    gpio_write(fake_pa5, true);
    check("BSRR after gpio_write(1)", ram_port.BSRR, 0x00000020u);
    gpio_write(fake_pa5, false);
    check("BSRR after gpio_write(0)", ram_port.BSRR, 0x00200000u);
    (void)gpio_init(fake_pa5, &k_led);
    check("MODER after gpio_init   ", ram_port.MODER, 0xA8000400u);
    check("OTYPER                  ", ram_port.OTYPER, 0x00000000u);

    console_puts("part 2: same driver against GPIOA at ");
    console_put_hex32(GPIOA_BASE_ADDR);
    console_puts("\n");
    gpio_regs_t *const gpioa = (gpio_regs_t *)GPIOA_BASE_ADDR;
    const gpio_pin_t pa5 = { gpioa, 5u };
    (void)gpio_clock_enable((volatile uint32_t *)RCC_AHB1ENR_ADDR, 0u);
    (void)gpio_init(pa5, &k_led);
    gpio_write(pa5, true);
    /* Reset value 0xA8000000, PA2/PA3 alternate (console_init), PA5 output. */
    const uint32_t moder = gpioa->MODER;
    show("MODER", moder, 0xA80004A0u);
    show("ODR  ", gpioa->ODR, 0x00000020u);
    if (moder == 0u) {
        console_puts("  -> this machine discards GPIO writes (QEMU does not model the port)\n");
    }

    console_puts(failures == 0 ? "RESULT: PASS (part 1)\n" : "RESULT: FAIL (part 1)\n");
    return failures;
}
