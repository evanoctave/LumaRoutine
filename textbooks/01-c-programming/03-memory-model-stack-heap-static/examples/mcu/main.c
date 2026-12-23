/*
 * main.c - the memory model on a microcontroller, run under QEMU (-M lm3s6965evb).
 *
 * Shows, with real addresses:
 *   1. the memory map the linker script created (flash vs RAM, load vs run address);
 *   2. where objects of each storage class ended up;
 *   3. measuring stack usage with a painted stack (watermarking);
 *   4. a stack overflow that corrupts .bss and raises no fault at all.
 *
 * Not run on physical hardware. The only device access is one write-only register of the
 * emulated UART; chapter tb-4-03 covers memory-mapped I/O.
 */
#include "demo.h"

#define UART0_DATA (*(volatile uint32_t *)0x4000C000u) /* lm3s6965 UART0 data register */

/* ---- minimal output -------------------------------------------------------------------- */
static void put_char(char c)
{
    UART0_DATA = (uint32_t)(unsigned char)c;
}

static void put_str(const char *s)
{
    while (*s != '\0') {
        put_char(*s++);
    }
}

static void put_hex(uint32_t value)
{
    static const char digits[] = "0123456789abcdef"; /* const + static -> .rodata (flash) */
    int shift;

    put_str("0x");
    for (shift = 28; shift >= 0; shift -= 4) {
        put_char(digits[(value >> shift) & 0xFu]);
    }
}

static void put_dec(uint32_t value)
{
    char buffer[10]; /* automatic: 10 bytes of this function's frame */
    int n = 0;

    do {
        buffer[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u);
    while (n > 0) {
        put_char(buffer[--n]);
    }
}

static void put_line(const char *label, uint32_t address, const char *where)
{
    put_str(label);
    put_hex(address);
    put_str(where);
    put_char('\n');
}

/* Semihosting SYS_EXIT: asks the debugger (here: QEMU) to end the session. */
void demo_exit(void)
{
    register uint32_t r0 __asm__("r0") = 0x18u;    /* SYS_EXIT */
    register uint32_t r1 __asm__("r1") = 0x20026u; /* ADP_Stopped_ApplicationExit */

    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {
    }
}

void HardFault_Handler(void)
{
    put_str("\n*** HardFault ***\n");
    demo_exit();
}

/* ---- objects of every storage class ---------------------------------------------------- */
uint32_t g_boot_count = 3;                         /* .data: value 3 stored in flash, copied */
static uint32_t g_ticks;                           /* .bss: zeroed by Reset_Handler          */
static uint8_t g_rx_buffer[64];                    /* .bss                                   */
static const uint16_t k_gain_table[4] = {100, 200, 400, 800}; /* .rodata: stays in flash    */

/* ---- stack measurement ----------------------------------------------------------------- */

/* Bytes of stack that have been used at some point since stack_paint() ran: scan upwards
 * from the lowest address until the first word that no longer holds the pattern. */
static uint32_t stack_high_water(void)
{
    const uint32_t *p = _sstack;

    while (p < _estack && *p == STACK_PAINT) {
        p++;
    }
    return (uint32_t)((const uint8_t *)_estack - (const uint8_t *)p);
}

/* Recursion with a visible frame. noinline and the use of `pad` after the call keep the
 * compiler from flattening it into a loop. */
__attribute__((noinline)) static uint32_t recurse(uint32_t depth)
{
    volatile uint8_t pad[24];
    uint32_t i;
    uint32_t result = depth;

    for (i = 0; i < sizeof pad; i++) {
        pad[i] = 0xA5u; /* recognisable when it lands somewhere it should not */
    }
    if (depth > 1u) {
        result += recurse(depth - 1u);
    }
    return result + (pad[0] & 0u);
}

static void show_control(const char *when)
{
    put_str(when);
    put_str(" setpoint_rpm=");
    put_hex(g_control.setpoint_rpm);
    put_str(" limit_rpm=");
    put_hex(g_control.limit_rpm);
    put_str(" enabled=");
    put_hex(g_control.enabled);
    put_str(" fault_count=");
    put_hex(g_control.fault_count);
    put_char('\n');
}

int main(void)
{
    uint32_t local_in_main = 0;
    uint32_t size = (uint32_t)((const uint8_t *)_estack - (const uint8_t *)_sstack);
    uint32_t used4;
    uint32_t used8;
    uint32_t per_frame;
    uint32_t fixed;
    uint32_t depth;

    put_str("== memory map from the linker script ==\n");
    put_line(".data load address (LMA)   ", (uint32_t)_sidata, "  flash");
    put_line(".data run address  (VMA)   ", (uint32_t)_sdata, "  RAM");
    put_line(".data end                  ", (uint32_t)_edata, "");
    put_line(".bss start                 ", (uint32_t)_sbss, "  RAM, zeroed by startup");
    put_line(".bss end                   ", (uint32_t)_ebss, "");
    put_line("stack lowest address       ", (uint32_t)_sstack, "  RAM");
    put_line("stack top = initial SP     ", (uint32_t)_estack, "");

    put_str("\n== where objects live ==\n");
    put_line("function main              ", (uint32_t)main, "  flash (.text); bit 0 = Thumb");
    put_line("const k_gain_table         ", (uint32_t)k_gain_table, "  flash (.rodata)");
    put_line("g_boot_count (= 3)         ", (uint32_t)&g_boot_count, "  RAM (.data)");
    put_line("g_ticks (= 0)              ", (uint32_t)&g_ticks, "  RAM (.bss)");
    put_line("g_rx_buffer                ", (uint32_t)g_rx_buffer, "  RAM (.bss)");
    put_line("g_control                  ", (uint32_t)&g_control, "  RAM (.bss), last object");
    put_line("local_in_main              ", (uint32_t)&local_in_main, "  RAM (stack)");
    put_str("g_boot_count = ");
    put_dec(g_boot_count);
    put_str(", g_ticks = ");
    put_dec(g_ticks);
    put_str(", k_gain_table[3] = ");
    put_dec(k_gain_table[3]);
    put_str(", g_rx_buffer[63] = ");
    put_dec(g_rx_buffer[63]);
    put_char('\n');

    put_str("\n== stack watermark (stack size ");
    put_dec(size);
    put_str(" bytes) ==\n");
    put_str("high water so far:        ");
    put_dec(stack_high_water());
    put_str(" bytes\n");
    (void)recurse(4);
    used4 = stack_high_water();
    put_str("after recurse(4):         ");
    put_dec(used4);
    put_str(" bytes\n");
    (void)recurse(8);
    used8 = stack_high_water();
    put_str("after recurse(8):         ");
    put_dec(used8);
    put_str(" bytes\n");
    per_frame = (used8 - used4) / 4u;
    fixed = used4 - 4u * per_frame;
    put_str("=> one frame of recurse() = ");
    put_dec(per_frame);
    put_str(" bytes; everything else on the path = ");
    put_dec(fixed);
    put_str(" bytes\n");

    /* Choose the smallest depth that runs at least one whole frame past the stack. */
    depth = (size - fixed) / per_frame + 2u;
    g_control.setpoint_rpm = 1500u;
    g_control.limit_rpm = 3000u;
    g_control.enabled = 1u;
    g_control.fault_count = 0u;

    put_str("\n== overflow: recurse(");
    put_dec(depth);
    put_str(") needs ");
    put_dec(fixed + depth * per_frame);
    put_str(" bytes of a ");
    put_dec(size);
    put_str("-byte stack ==\n");
    show_control("before:");
    (void)recurse(depth);
    show_control("after: ");
    put_str("the recursion returned normally and no fault was raised\n");
    put_str("high water now:           ");
    put_dec(stack_high_water());
    put_str(" of ");
    put_dec(size);
    put_str(" bytes -> the paint is gone: overflow detected after the fact\n");
    return 0;
}
