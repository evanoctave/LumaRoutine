/** @file Arm semihosting, compiled only into the QEMU smoke build: on a board without a
 * debugger the BKPT faults. Operation numbers: Arm "Semihosting for AArch32 and AArch64". */
#ifndef SEMIHOST_H
#define SEMIHOST_H

#include <stdint.h>

static inline void semihost_call(uint32_t op, const void *arg) {
    register uint32_t r0 __asm__("r0") = op;
    register const void *r1 __asm__("r1") = arg;
    __asm__ volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
}

static inline void semihost_write0(const char *s) {
    semihost_call(0x04u, s); /* SYS_WRITE0 */
}

static inline void semihost_exit(int code) {
    const uint32_t block[2] = {0x20026u, (uint32_t)code}; /* ADP_Stopped_ApplicationExit */
    semihost_call(0x20u, block);                          /* SYS_EXIT_EXTENDED */
}

#endif
