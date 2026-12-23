/* addr2region: decode addresses into the STM32F446RE memory map.
 *
 *   ./addr2region 0x40004400 0x2001FFF0 0xE000ED00     explain each address
 *   ./addr2region --dump                               machine-readable peripheral table
 *                                                      (consumed by tools/verify_against_cmsis.py)
 *
 * Host tool. It models the map; it does not talk to a chip.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "memmap.h"

/* Parse a C-style unsigned 32-bit literal ("0x40004400", "1073759232"); reject junk and
 * anything that does not fit in 32 bits. Returns true on success. */
static bool parse_u32(const char *text, uint32_t *out)
{
    if (text[0] == '\0' || text[0] == '-' || text[0] == '+') {
        return false;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || v > 0xFFFFFFFFull) {
        return false;
    }
    *out = (uint32_t)v;
    return true;
}

static void explain(uint32_t addr)
{
    const mm_arch_region_t   *arch = mm_arch_region(addr);
    const mm_device_region_t *dev  = mm_device_region(addr);
    const mm_periph_t        *per  = mm_peripheral(addr);

    printf("0x%08lX\n", (unsigned long)addr);
    printf("  architecture : %s region 0x%08lX-0x%08lX%s\n", arch->name,
           (unsigned long)arch->first, (unsigned long)arch->last,
           arch->xn ? " (execute-never)" : "");

    if (per != NULL) {
        printf("  STM32F446RE  : %s + 0x%03lX on %s\n", per->name,
               (unsigned long)(addr - per->base), mm_bus_name(per->bus));
        if (per->enr != NULL) {
            printf("  clock gate   : RCC->%s bit %d (%s) must be set before any access\n",
                   per->enr, per->en_bit, per->en_name);
        } else if (per->bus == MM_BUS_PPB) {
            printf("  clock gate   : none - core peripheral, clocked whenever the core runs\n");
        } else {
            printf("  clock gate   : none in the RCC enable registers\n");
        }
    } else if (dev != NULL) {
        printf("  STM32F446RE  : %s + 0x%lX - %s\n", dev->name,
               (unsigned long)(addr - dev->first), dev->what);
        if (dev->first == 0x00000000u) {
            printf("  note         : with BOOT0 low this is the same cell as 0x%08lX\n",
                   (unsigned long)(0x08000000u + addr));
        }
    } else if (mm_bus_of(addr) != MM_BUS_NONE) {
        printf("  STM32F446RE  : reserved address in the %s range - no peripheral decodes it\n",
               mm_bus_name(mm_bus_of(addr)));
    } else {
        printf("  STM32F446RE  : nothing is mapped here - expect a bus fault on access\n");
    }
}

static void dump(void)
{
    size_t n = 0;
    const mm_periph_t *t = mm_periph_table(&n);
    for (size_t i = 0; i < n; i++) {
        /* name base size bus enr bit en_name cmsis_base ; "-" stands for "none" */
        printf("%s\t0x%08lX\t0x%lX\t%s\t%s\t%d\t%s\t%s\n", t[i].name,
               (unsigned long)t[i].base, (unsigned long)t[i].size, mm_bus_name(t[i].bus),
               t[i].enr != NULL ? t[i].enr : "-", t[i].en_bit,
               t[i].en_name != NULL ? t[i].en_name : "-",
               t[i].cmsis_base != NULL ? t[i].cmsis_base : "");
    }
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--dump") == 0) {
        dump();
        return EXIT_SUCCESS;
    }
    if (argc < 2) {
        fprintf(stderr, "usage: %s ADDRESS [ADDRESS ...]   (hex with 0x, or decimal)\n"
                        "       %s --dump\n", argv[0], argv[0]);
        return EXIT_FAILURE;
    }
    int status = EXIT_SUCCESS;
    for (int i = 1; i < argc; i++) {
        uint32_t addr = 0;
        if (!parse_u32(argv[i], &addr)) {
            fprintf(stderr, "%s: not a 32-bit address: '%s'\n", argv[0], argv[i]);
            status = EXIT_FAILURE;
            continue;
        }
        explain(addr);
    }
    return status;
}
