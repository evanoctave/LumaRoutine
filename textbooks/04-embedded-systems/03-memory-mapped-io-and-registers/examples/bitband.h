/**
 * @file bitband.h
 * @brief Bit-band alias address arithmetic for Cortex-M3/M4 (ARMv7-M optional feature; the
 *        STM32F4 implements it, and so does QEMU's STM32F405 model).
 *
 * One bit of the bit-band region is aliased by one 32-bit word of the alias region:
 *
 *   alias = alias_base + (byte_offset * 32) + (bit * 4)
 *
 *   region 0x20000000..0x200FFFFF (SRAM)        -> alias base 0x22000000
 *   region 0x40000000..0x400FFFFF (peripherals) -> alias base 0x42000000
 *
 * The same numbers are in stm32f446xx.h as SRAM_BB_BASE / PERIPH_BB_BASE.
 */
#ifndef ENGOS_TB403_BITBAND_H
#define ENGOS_TB403_BITBAND_H

#include <stdint.h>

#define BITBAND_REGION_SIZE 0x00100000u /* 1 MiB of bit-band region per alias region */

/**
 * Alias word address for bit `bit` (0..31) of the 32-bit word at `addr`.
 * Returns 0 when `addr` is not inside one of the two bit-band regions.
 */
static inline uint32_t bitband_alias_addr(uint32_t addr, uint32_t bit)
{
    uint32_t region = addr & 0xF0000000u;                 /* 0x20000000 or 0x40000000 */
    uint32_t offset = addr - region;                      /* byte offset inside the region */

    if ((region != 0x20000000u && region != 0x40000000u) || offset >= BITBAND_REGION_SIZE ||
        bit > 31u) {
        return 0u;
    }
    return region + 0x02000000u + (offset * 32u) + (bit * 4u);
}

#endif /* ENGOS_TB403_BITBAND_H */
