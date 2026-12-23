/* main.c - drives work.c and checks the results. Its return value (number of failed checks) is
 * the QEMU exit status. */
#include <stdint.h>
#include "uart_console.h"
#include "work.h"

#ifdef ENABLE_FPU
/* Coprocessor Access Control Register, SCB->CPACR at 0xE000ED88 (core_cm4.h: SCB_BASE + 0x088).
 * Fields CP10 and CP11 (bits 20-23) = 0b11 each grant full access to the floating-point unit.
 * Out of reset they are 0 and every FPU instruction raises a UsageFault (NOCP). A real project
 * does this in SystemInit, before any code that might touch the FPU. */
#define SCB_CPACR (*(volatile uint32_t *)0xE000ED88u)
__attribute__((noinline)) static void fpu_enable(void)
{
    SCB_CPACR |= (0xFu << 20);
    __asm__ volatile ("dsb\n\tisb");        /* make sure the new setting is in effect */
}
#endif

int main(void)
{
    int failures = 0;
    static struct sample s;                 /* static: 256 bytes do not belong on the stack */

    console_init();
#ifdef ENABLE_FPU
    fpu_enable();
    console_puts("FPU enabled through CPACR\n");
#endif

    s.id = 7u;
    for (uint32_t i = 0; i < sizeof s.payload; i++) {
        s.payload[i] = (uint8_t)i;
    }
    record(&s);
    console_puts("struct copy   : last id = ");
    console_put_u32(g_last.id);
    console_puts(", payload[251] = ");
    console_put_u32(g_last.payload[251]);
    console_puts("\n");
    if (g_last.id != 7u || g_last.payload[251] != 251u) { failures++; }

    make_blank(&s, 9u);
    console_puts("zero-init     : id = ");
    console_put_u32(s.id);
    console_puts(", payload[251] = ");
    console_put_u32(s.payload[251]);
    console_puts("\n");
    if (s.id != 9u || s.payload[251] != 0u) { failures++; }

    uint32_t avg = average_ns(10000000000ull, 4u);        /* 10 s in ns: needs 64 bits */
    console_puts("64-bit divide : 10000000000 / 4 = ");
    console_put_u32(avg);
    console_puts("\n");
    if (avg != 2500000000u) { failures++; }

    uint32_t scaled = (uint32_t)scale(2.0f);
    console_puts("float multiply: 2.0 * 1.5 = ");
    console_put_u32(scaled);
    console_puts("\n");
    if (scaled != 3u) { failures++; }

    console_puts(failures == 0 ? "PASS\n" : "FAIL\n");
    return failures;
}
