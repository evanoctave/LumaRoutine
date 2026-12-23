/* main.c - SOLUTION to exercise 7: proves that objects in both RAM regions are initialised. */
#include <stdint.h>
#include "uart_console.h"

#define IN_SRAM2_DATA __attribute__((section(".sram2_data")))
#define IN_SRAM2_BSS  __attribute__((section(".sram2_bss")))

uint32_t               g_normal     = 0x11112222u;           /* .data       -> SRAM1 */
uint32_t               g_normal_zero;                        /* .bss        -> SRAM1 */
IN_SRAM2_DATA uint32_t g_fast_gain  = 0x33334444u;           /* .sram2_data -> SRAM2 */
IN_SRAM2_DATA uint8_t  g_fast_lut[5] = { 9u, 8u, 7u, 6u, 5u };
IN_SRAM2_BSS  uint32_t g_fast_accum[8];                      /* .sram2_bss  -> SRAM2 */

static int in_sram2(const void *p)
{
    uint32_t a = (uint32_t)(uintptr_t)p;
    return a >= 0x2001C000u && a < 0x20020000u;
}

static void show(const char *label, const void *address, uint32_t value)
{
    console_puts(label);
    console_put_hex32((uint32_t)(uintptr_t)address);
    console_puts(" = ");
    console_put_hex32(value);
    console_puts("\n");
}

int main(void)
{
    int failures = 0;

    console_init();
    show("g_normal      @ ", &g_normal, g_normal);
    show("g_normal_zero @ ", &g_normal_zero, g_normal_zero);
    show("g_fast_gain   @ ", &g_fast_gain, g_fast_gain);
    show("g_fast_lut[4] @ ", &g_fast_lut[4], g_fast_lut[4]);
    show("g_fast_accum  @ ", g_fast_accum, g_fast_accum[7]);

    if (g_normal != 0x11112222u || g_normal_zero != 0u)       { failures++; }
    if (!in_sram2(&g_fast_gain) || g_fast_gain != 0x33334444u) { failures++; }
    if (!in_sram2(g_fast_lut) || g_fast_lut[4] != 5u)          { failures++; }
    if (!in_sram2(g_fast_accum) || g_fast_accum[7] != 0u)      { failures++; }
    if (in_sram2(&g_normal) || in_sram2(&g_normal_zero))       { failures++; }

    console_puts(failures == 0 ? "PASS\n" : "FAIL\n");
    return failures;
}
