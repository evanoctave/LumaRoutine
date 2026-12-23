/* main.c - SOLUTION to exercise 11: call a function that executes from RAM and prove it. */
#include <stdint.h>
#include "uart_console.h"

/* noinline: an inlined copy would run from flash inside the caller. */
__attribute__((section(".ramfunc"), noinline))
static uint32_t sum_from_ram(const uint32_t *v, uint32_t n, uint32_t *pc_seen)
{
    uint32_t pc;
    __asm__ volatile ("mov %0, pc" : "=r"(pc));
    *pc_seen = pc;

    uint32_t sum = 0u;
    for (uint32_t i = 0; i < n; i++) {
        sum += v[i];
    }
    return sum;
}

static void show(const char *label, uint32_t value)
{
    console_puts(label);
    console_put_hex32(value);
    console_puts("\n");
}

int main(void)
{
    static const uint32_t values[4] = { 1u, 2u, 3u, 4u };
    uint32_t pc = 0u;

    console_init();
    /* volatile pointer: forces a real call through the run address. */
    uint32_t (*volatile fn)(const uint32_t *, uint32_t, uint32_t *) = sum_from_ram;
    uint32_t sum = fn(values, 4u, &pc);
    /* A direct call from flash: 0x2000_0000 is beyond the reach of BL, so the linker inserts a
     * veneer (see `make inspect`). */
    uint32_t direct = sum_from_ram(values, 4u, &pc);

    show("function pointer = ", (uint32_t)(uintptr_t)fn);
    show("pc inside it     = ", pc);
    show("sum              = ", sum);

    int ok = sum == 10u && direct == 10u && pc >= 0x20000000u && pc < 0x20020000u;
    console_puts(ok ? "PASS\n" : "FAIL\n");
    return ok ? 0 : 1;
}
