/* Bare-metal demonstration of unaligned access on Armv6-M (Cortex-M0) and
 * Armv7-M (Cortex-M3). Runs under QEMU with semihosting; never run on hardware.
 * The final load on each core faults ON PURPOSE. */
#include <stdint.h>

static uint32_t semihost(uint32_t op, const void *arg)
{
    register uint32_t r0 __asm__("r0") = op;
    register const void *r1 __asm__("r1") = arg;
    __asm__ volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
    return r0;
}

static void print(const char *s) { semihost(0x04, s); } /* SYS_WRITE0 */

static void print_hex(uint32_t v)
{
    char s[12] = "0x00000000\n";
    for (int i = 0; i < 8; i++) {
        s[9 - i] = "0123456789abcdef"[(v >> (4 * i)) & 0xFu];
    }
    print(s);
}

static void quit(void)
{
    semihost(0x18, (const void *)0x20026); /* SYS_EXIT, ApplicationExit */
    for (;;) {
    }
}

struct __attribute__((packed)) packed_rec {
    uint8_t tag;
    uint32_t value; /* offset 1 */
};

__attribute__((noinline)) static uint32_t read_member(const struct packed_rec *p)
{
    return p->value; /* the compiler knows p->value may be unaligned */
}

static uint32_t load_word(const void *p)
{
    uint32_t v;
    __asm__ volatile("ldr %0, [%1]" : "=r"(v) : "r"(p) : "memory");
    return v;
}

int main(void)
{
    _Alignas(8) uint8_t buf[12] = {0x00, 0x44, 0x33, 0x22, 0x11, 0x88, 0x77, 0x66, 0x55};

    print("packed member read: ");
    print_hex(read_member((const struct packed_rec *)buf));

    print("LDR from buf+1:     ");
    print_hex(load_word(buf + 1));

#if __ARM_ARCH >= 7
    print("LDRD from buf+1:    ");
    uint32_t lo, hi;
    __asm__ volatile("ldrd %0, %1, [%2]" : "=r"(lo), "=r"(hi) : "r"(buf + 1) : "memory");
    print_hex(lo ^ hi);
#endif
    print("no fault\n");
    quit();
}

static void hardfault_handler(void)
{
    print("\nHardFault\n");
#if __ARM_ARCH >= 7
    /* CFSR exists on Armv7-M only. Bit 24 is UFSR.UNALIGNED. */
    print("CFSR = ");
    print_hex(*(volatile uint32_t *)0xE000ED28u);
#endif
    quit();
}

void reset_handler(void)
{
    main();
    quit();
}

__attribute__((section(".vectors"), used)) static void (*const vectors[])(void) = {
    (void (*)(void))(uintptr_t)0x20002000u, /* initial stack pointer */
    reset_handler,
    hardfault_handler, /* NMI */
    hardfault_handler, /* HardFault */
};
