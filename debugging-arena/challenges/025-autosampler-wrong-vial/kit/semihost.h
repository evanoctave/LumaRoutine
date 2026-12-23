/* Arm semihosting helpers (BKPT 0xAB) for Cortex-M.
 *
 * Semihosting lets target code ask the debugger/emulator to do host I/O. We use it for two
 * things only: printing a string and ending the QEMU run with an exit status, which is what
 * makes `make test` possible for firmware. On real hardware WITHOUT a debugger attached a
 * BKPT escalates to HardFault, so compile with -DNO_SEMIHOSTING for a board that runs alone.
 *
 * Reference: Arm "Semihosting for AArch32 and AArch64" specification
 * (operations SYS_WRITE0 = 0x04, SYS_EXIT = 0x18, SYS_EXIT_EXTENDED = 0x20).
 */
#ifndef ENGOS_SEMIHOST_H
#define ENGOS_SEMIHOST_H

#include <stdint.h>

#define SEMIHOST_SYS_WRITE0        0x04u
#define SEMIHOST_SYS_EXIT_EXTENDED 0x20u
#define ADP_STOPPED_APPLICATION_EXIT 0x20026u

static inline uint32_t semihost_call(uint32_t op, void *arg)
{
#ifdef NO_SEMIHOSTING
    (void)op; (void)arg;
    return 0u;
#else
    register uint32_t r0 __asm__("r0") = op;
    register void    *r1 __asm__("r1") = arg;
    __asm__ volatile ("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
    return r0;
#endif
}

/* Print a NUL-terminated string on the host console. */
static inline void semihost_write0(const char *s)
{
    (void)semihost_call(SEMIHOST_SYS_WRITE0, (void *)(uintptr_t)s);
}

/* Terminate the emulator; `code` becomes QEMU's process exit status. */
static inline void semihost_exit(int code)
{
    uint32_t block[2] = { ADP_STOPPED_APPLICATION_EXIT, (uint32_t)code };
    (void)semihost_call(SEMIHOST_SYS_EXIT_EXTENDED, block);
}

#endif /* ENGOS_SEMIHOST_H */
