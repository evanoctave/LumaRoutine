/* Solution to exercise 7: bit-band alias address of one bit.
 *
 * Armv7-M maps each bit of the first 1 MiB of the SRAM region (0x20000000) and of the
 * Peripheral region (0x40000000) to its own 32-bit word in an alias region 0x02000000 above
 * the region base:  alias = alias_base + 32 * byte_offset + 4 * bit.
 * Cross-check: stm32f446xx.h defines SRAM2_BB_BASE = 0x22380000 for SRAM2_BASE = 0x2001C000,
 * and 0x22000000 + 32 * 0x1C000 = 0x22380000.
 */
#include "ex_solutions.h"

#define BB_REGION_SIZE 0x00100000u   /* 1 MiB of bit-band region ...            */
#define BB_ALIAS_OFFSET 0x02000000u  /* ... aliased 32 MiB above the region base */

uint32_t bitband_alias(uint32_t addr, unsigned bit)
{
    uint32_t base;
    if (addr >= 0x20000000u && addr - 0x20000000u < BB_REGION_SIZE) {
        base = 0x20000000u;
    } else if (addr >= 0x40000000u && addr - 0x40000000u < BB_REGION_SIZE) {
        base = 0x40000000u;
    } else {
        return 0u;                   /* not bit-bandable */
    }
    /* `bit` may run to 31 when `addr` is the address of a 32-bit register: bit 8 of the word
     * at A is bit 0 of the byte at A + 1 on a little-endian core, and 32 * 1 == 4 * 8. The
     * last byte of the region accepts only bits 0..7. */
    if (bit > 31u || (addr - base) + bit / 8u >= BB_REGION_SIZE) {
        return 0u;
    }
    return base + BB_ALIAS_OFFSET + 32u * (addr - base) + 4u * (uint32_t)bit;
}
