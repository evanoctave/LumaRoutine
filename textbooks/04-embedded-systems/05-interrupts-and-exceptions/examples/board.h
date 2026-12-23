/* Shared helpers for the chapter's QEMU programs.
 *
 * Register and function names come from the vendored CMSIS headers, so the same source is
 * valid for a STM32F446RE. Output goes through semihosting, which needs QEMU or a debugger.
 */
#ifndef CH_BOARD_H
#define CH_BOARD_H

#include <stdint.h>
#include "stm32f446xx.h"
#include "semihost.h"

static inline void put_str(const char *s) { semihost_write0(s); }

static inline void put_u32(uint32_t v)
{
    char buf[11];
    int i = 10;
    buf[i] = '\0';
    do { buf[--i] = (char)('0' + v % 10u); v /= 10u; } while (v != 0u);
    put_str(&buf[i]);
}

static inline void put_hex(uint32_t v)
{
    char buf[11] = "0x00000000";
    for (int i = 9; i >= 2; i--, v >>= 4) {
        buf[i] = "0123456789ABCDEF"[v & 0xFu];
    }
    put_str(buf);
}

static inline void show_u32(const char *label, uint32_t v)
{
    put_str(label); put_u32(v); put_str("\n");
}

static inline void show_hex(const char *label, uint32_t v)
{
    put_str(label); put_hex(v); put_str("\n");
}

/* Pend an interrupt from software and do not continue until the core has had the chance to
 * take it: DSB completes the store to the NVIC, ISB refetches so the exception is recognised. */
static inline void pend_now(IRQn_Type irq)
{
    NVIC_SetPendingIRQ(irq);
    __DSB();
    __ISB();
}

#endif /* CH_BOARD_H */
