/**
 * @file
 * Arm semihosting: the debugger or emulator performs I/O for the target (BKPT 0xAB on
 * Cortex-M). On hardware with no debugger attached that BKPT faults, so build boards that run
 * alone with `make SEMIHOSTING=0`; both functions then do nothing.
 * Operation numbers: Arm "Semihosting for AArch32 and AArch64" specification.
 */
#ifndef SEMIHOST_H
#define SEMIHOST_H

#include <stdint.h>

#ifndef USE_SEMIHOSTING
#define USE_SEMIHOSTING 1
#endif

static inline void semihost_call(uint32_t op, const void *arg) {
#if USE_SEMIHOSTING
    register uint32_t r0 __asm__("r0") = op;
    register const void *r1 __asm__("r1") = arg;
    __asm__ volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
#else
    (void)op;
    (void)arg;
#endif
}

/** Print a NUL-terminated string on the host console (SYS_WRITE0). */
static inline void semihost_write0(const char *s) {
    semihost_call(0x04u, s);
}

/** End the emulator run with @p code as its exit status (SYS_EXIT_EXTENDED). */
static inline void semihost_exit(int code) {
    /* 0x20026 is ADP_Stopped_ApplicationExit. */
    const uint32_t block[2] = {0x20026u, (uint32_t)code};
    semihost_call(0x20u, block);
}

#endif
