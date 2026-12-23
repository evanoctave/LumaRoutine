/**
 * @file memmap.h
 * @brief A table-driven model of the Cortex-M4 / STM32F446RE address space.
 *
 * This is a HOST-side lookup model, not firmware. It answers the question a firmware engineer
 * asks whenever an address shows up in a debugger, a fault register or a map file: "what is
 * at this address, which bus is it on, and which clock gate guards it?"
 *
 * Three layers, from most general to most specific:
 *   1. the architectural regions every Armv7-M core has (Armv7-M ARM, "The system address map");
 *   2. the memories ST placed inside those regions on the STM32F446RE;
 *   3. the peripherals, one table row each, with their bus and RCC enable bit.
 *
 * Every peripheral base address and enable-bit position in memmap.c is cross-checked against
 * the vendored CMSIS headers by tools/verify_against_cmsis.py (`make test`).
 */
#ifndef TB401_MEMMAP_H
#define TB401_MEMMAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** One of the fixed 4 GiB address-space regions defined by the Armv7-M architecture. */
typedef struct {
    const char *name;       /**< architectural name, e.g. "Peripheral" */
    uint32_t    first;      /**< first address in the region */
    uint32_t    last;       /**< last address in the region (inclusive) */
    bool        xn;         /**< true if the default memory map marks it execute-never */
    const char *purpose;    /**< what the architecture intends to live here */
} mm_arch_region_t;

/** A memory (not a peripheral) that ST placed in the map of the STM32F446RE. */
typedef struct {
    const char *name;       /**< e.g. "SRAM1" */
    uint32_t    first;
    uint32_t    last;       /**< inclusive */
    const char *what;       /**< one-line description */
} mm_device_region_t;

/** The bus an address is reached through. Decides its clock (HCLK, PCLK1, PCLK2). */
typedef enum {
    MM_BUS_NONE = 0,        /**< not a peripheral address */
    MM_BUS_APB1,            /**< low-speed peripheral bus, clocked by PCLK1 */
    MM_BUS_APB2,            /**< high-speed peripheral bus, clocked by PCLK2 */
    MM_BUS_AHB1,
    MM_BUS_AHB2,
    MM_BUS_AHB3,
    MM_BUS_PPB              /**< Cortex-M private peripheral bus (inside the core) */
} mm_bus_t;

/** One peripheral instance. */
typedef struct {
    const char *name;       /**< CMSIS instance name, e.g. "USART2" */
    uint32_t    base;       /**< first address */
    uint32_t    size;       /**< bytes of address space decoded for it */
    mm_bus_t    bus;
    const char *enr;        /**< RCC enable register ("APB1ENR", ...) or NULL if it has no gate */
    int         en_bit;     /**< bit number in that register, or -1 */
    const char *en_name;    /**< CMSIS bit name stem, e.g. "USART2EN", or NULL */
    const char *cmsis_base; /**< CMSIS base-address macro if it is not "<name>_BASE", else NULL */
} mm_periph_t;

/** Architectural region containing @p addr. Never returns NULL: the regions tile 4 GiB. */
const mm_arch_region_t *mm_arch_region(uint32_t addr);

/** STM32F446RE memory containing @p addr, or NULL if no on-chip memory is there. */
const mm_device_region_t *mm_device_region(uint32_t addr);

/** Peripheral whose address window contains @p addr, or NULL. */
const mm_periph_t *mm_peripheral(uint32_t addr);

/** Bus implied by the address alone (from the STM32F446 bus address ranges). */
mm_bus_t mm_bus_of(uint32_t addr);

/** Printable bus name ("APB1", ..., "-" for MM_BUS_NONE). */
const char *mm_bus_name(mm_bus_t bus);

/** Read-only access to the tables, for tests and for `addr2region --dump`. */
const mm_arch_region_t   *mm_arch_table(size_t *count);
const mm_device_region_t *mm_device_table(size_t *count);
const mm_periph_t        *mm_periph_table(size_t *count);

#endif /* TB401_MEMMAP_H */
