/* main.c - application for the from-scratch image. It reports where the linker put things and
 * checks that Reset_Handler really initialised .data and .bss; its return value becomes the
 * QEMU exit status, so `make test` passes only if every check holds. */
#include <stdint.h>
#include "uart_console.h"                   /* from the kit: polling console on USART2 */

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;   /* linker-script symbols */

uint32_t              g_boot_magic = 0xC0FFEE42u;        /* .data   : RAM, initial value in flash */
uint32_t              g_zeroed;                          /* .bss    : RAM, no bytes in the image  */
static volatile uint32_t g_ticks;                        /* .bss    : written by the ISR          */
const uint32_t        k_table[4] = { 1u, 2u, 3u, 5u };   /* .rodata : stays in flash              */

#define SYST_CSR (*(volatile uint32_t *)0xE000E010u)     /* SysTick control and status */
#define SYST_RVR (*(volatile uint32_t *)0xE000E014u)     /* SysTick reload value       */
#define SYST_CVR (*(volatile uint32_t *)0xE000E018u)     /* SysTick current value      */

/* A strong definition: the linker prefers it to the weak alias in startup.c, so vector 15 now
 * holds this function's address. No registration call exists or is needed. */
void SysTick_Handler(void)
{
    g_ticks++;
}

static void show(const char *label, uint32_t value)
{
    console_puts(label);
    console_put_hex32(value);
    console_puts("\n");
}

static uint32_t read_msp(void)
{
    uint32_t sp;
    __asm__ volatile ("mrs %0, msp" : "=r"(sp));
    return sp;
}

int main(void)
{
    int failures = 0;
    const uint32_t *vt = (const uint32_t *)0x08000000u;   /* the table as the core sees it */

    console_init();
    console_puts("from-scratch image: reset -> Reset_Handler -> main\n");
    show("  vector[0] (initial MSP)   = ", vt[0]);
    show("  vector[1] (reset vector)  = ", vt[1]);
    show("  _sidata  (.data in flash) = ", (uint32_t)(uintptr_t)&_sidata);
    show("  _sdata                    = ", (uint32_t)(uintptr_t)&_sdata);
    show("  _edata                    = ", (uint32_t)(uintptr_t)&_edata);
    show("  _sbss                     = ", (uint32_t)(uintptr_t)&_sbss);
    show("  _ebss                     = ", (uint32_t)(uintptr_t)&_ebss);
    show("  _estack                   = ", (uint32_t)(uintptr_t)&_estack);
    show("  MSP inside main           = ", read_msp());
    show("  &g_boot_magic (.data)     = ", (uint32_t)(uintptr_t)&g_boot_magic);
    show("  g_boot_magic              = ", g_boot_magic);
    show("  &g_zeroed (.bss)          = ", (uint32_t)(uintptr_t)&g_zeroed);
    show("  g_zeroed                  = ", g_zeroed);
    show("  k_table (.rodata)         = ", (uint32_t)(uintptr_t)k_table);

    if (g_boot_magic != 0xC0FFEE42u) { console_puts("FAIL: .data was not copied\n"); failures++; }
    if (g_zeroed != 0u)              { console_puts("FAIL: .bss was not zeroed\n");  failures++; }
    if ((vt[1] & 1u) == 0u)          { console_puts("FAIL: reset vector has no Thumb bit\n"); failures++; }
    if (vt[0] != (uint32_t)(uintptr_t)&_estack) { console_puts("FAIL: vector[0] != _estack\n"); failures++; }

    g_boot_magic++;                                       /* .data is writable: it lives in RAM */

    SYST_RVR = 16000u - 1u;                               /* 16 MHz reset clock / 16000 = 1 kHz */
    SYST_CVR = 0u;
    SYST_CSR = (1u << 2) | (1u << 1) | (1u << 0);         /* CLKSOURCE | TICKINT | ENABLE */
    while (g_ticks < 10u) { }
    SYST_CSR = 0u;
    console_puts("  SysTick_Handler ran ");
    console_put_u32(g_ticks);
    console_puts(" times through vector 15\n");

    console_puts(failures == 0 ? "PASS\n" : "FAIL\n");
    return failures;
}
