/**
 * @file semihost.h
 * @brief Minimal Arm semihosting output for QEMU: lets a bare-metal program print through
 *        the emulator (or a debug probe) without any UART driver.
 *
 * A semihosting call is the instruction `bkpt 0xAB` with the operation number in r0 and a
 * parameter in r1; QEMU started with -semihosting intercepts it. On real hardware without
 * a debugger attached the same instruction would fault - this is a debug-only channel.
 * Reference: Arm "Semihosting for AArch32 and AArch64".
 */
#ifndef SEMIHOST_H
#define SEMIHOST_H

#include <stdint.h>

#define SEMIHOST_SYS_WRITE0 0x04 /* r1 -> NUL-terminated string */
#define SEMIHOST_SYS_EXIT   0x18 /* r1 = reason code */
#define SEMIHOST_EXIT_OK    0x20026 /* ADP_Stopped_ApplicationExit */

static inline int semihost_call(int op, const void *arg)
{
    register int r0 __asm__("r0") = op;
    register const void *r1 __asm__("r1") = arg;
    __asm__ volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
    return r0;
}

static inline void sh_puts(const char *s)
{
    (void)semihost_call(SEMIHOST_SYS_WRITE0, s);
}

static inline void sh_hex(uint32_t value)
{
    char text[11] = "0x00000000";
    for (int i = 0; i < 8; i++) {
        text[9 - i] = "0123456789ABCDEF"[(value >> (4 * i)) & 0xFu];
    }
    sh_puts(text);
}

static inline void sh_dec(uint32_t value)
{
    char text[11];
    char *p = &text[10];
    *p = '\0';
    do {
        *--p = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);
    sh_puts(p);
}

static inline void sh_exit(void)
{
    (void)semihost_call(SEMIHOST_SYS_EXIT, (const void *)SEMIHOST_EXIT_OK);
    for (;;) {
    }
}

#endif /* SEMIHOST_H */
