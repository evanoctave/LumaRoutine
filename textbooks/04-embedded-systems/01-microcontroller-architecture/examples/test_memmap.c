/* Unit tests for the address-space model (memmap.c). Host only. */
#include "utest.h"
#include "memmap.h"

TEST(arch_regions_tile_the_whole_address_space)
{
    size_t n = 0;
    const mm_arch_region_t *t = mm_arch_table(&n);
    ASSERT_TRUE(n > 0u);
    EXPECT_EQ_UINT(0x00000000u, t[0].first);
    EXPECT_EQ_UINT(0xFFFFFFFFu, t[n - 1u].last);
    for (size_t i = 1; i < n; i++) {
        EXPECT_EQ_UINT(t[i - 1u].last + 1u, t[i].first);   /* no gap, no overlap */
    }
}

TEST(arch_region_boundaries)
{
    EXPECT_EQ_STR("Code",       mm_arch_region(0x00000000u)->name);
    EXPECT_EQ_STR("Code",       mm_arch_region(0x1FFFFFFFu)->name);
    EXPECT_EQ_STR("SRAM",       mm_arch_region(0x20000000u)->name);
    EXPECT_EQ_STR("Peripheral", mm_arch_region(0x40000000u)->name);
    EXPECT_EQ_STR("Peripheral", mm_arch_region(0x5FFFFFFFu)->name);
    EXPECT_EQ_STR("External RAM", mm_arch_region(0x60000000u)->name);
    EXPECT_EQ_STR("External device", mm_arch_region(0xA0000000u)->name);
    EXPECT_EQ_STR("Private peripheral bus", mm_arch_region(0xE000ED00u)->name);
    EXPECT_EQ_STR("Vendor-specific", mm_arch_region(0xFFFFFFFFu)->name);
}

TEST(default_execute_never_regions)
{
    EXPECT_FALSE(mm_arch_region(0x08000000u)->xn);   /* flash: code runs here            */
    EXPECT_FALSE(mm_arch_region(0x20000000u)->xn);   /* SRAM: code MAY run here          */
    EXPECT_TRUE(mm_arch_region(0x40020000u)->xn);    /* a GPIO register is never code    */
    EXPECT_TRUE(mm_arch_region(0xE000E010u)->xn);
}

TEST(device_memories)
{
    EXPECT_EQ_STR("main flash", mm_device_region(0x08000000u)->name);
    EXPECT_EQ_STR("main flash", mm_device_region(0x0807FFFFu)->name);
    EXPECT_NULL(mm_device_region(0x08080000u));      /* one past 512 KiB                 */
    EXPECT_EQ_STR("SRAM1", mm_device_region(0x2001BFFFu)->name);
    EXPECT_EQ_STR("SRAM2", mm_device_region(0x2001C000u)->name);
    EXPECT_NULL(mm_device_region(0x20020000u));      /* one past 128 KiB: the initial SP */
    EXPECT_EQ_STR("boot alias", mm_device_region(0x00000004u)->name);
    EXPECT_EQ_STR("unique ID", mm_device_region(0x1FFF7A10u)->name);
}

TEST(peripheral_lookup)
{
    const mm_periph_t *p = mm_peripheral(0x40004408u);        /* USART2->BRR */
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_STR("USART2", p->name);
    EXPECT_EQ_STR("APB1ENR", p->enr);
    EXPECT_EQ_INT(17, p->en_bit);

    p = mm_peripheral(0x40020014u);                           /* GPIOA->ODR  */
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_STR("GPIOA", p->name);
    EXPECT_EQ_INT(MM_BUS_AHB1, (int)p->bus);

    p = mm_peripheral(0x40023830u);                           /* RCC->AHB1ENR */
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_STR("RCC", p->name);
    EXPECT_NULL(p->enr);                                      /* nothing gates the gatekeeper */

    p = mm_peripheral(0xE000ED00u);                           /* SCB->CPUID  */
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_STR("SCB", p->name);

    EXPECT_NULL(mm_peripheral(0x40002400u));                  /* hole between TIM14 and RTC */
    EXPECT_NULL(mm_peripheral(0x20000000u));
}

TEST(peripheral_table_is_sorted_and_non_overlapping)
{
    size_t n = 0;
    const mm_periph_t *t = mm_periph_table(&n);
    for (size_t i = 0; i < n; i++) {
        EXPECT_TRUE(t[i].size > 0u);
        EXPECT_TRUE(t[i].base <= 0xFFFFFFFFu - (t[i].size - 1u));        /* window fits in 32 bits */
        if (i > 0u) {
            EXPECT_TRUE(t[i - 1u].base + t[i - 1u].size <= t[i].base);   /* sorted, disjoint       */
        }
    }
}

TEST(table_bus_agrees_with_address_ranges)
{
    size_t n = 0;
    const mm_periph_t *t = mm_periph_table(&n);
    for (size_t i = 0; i < n; i++) {
        EXPECT_EQ_INT((int)mm_bus_of(t[i].base), (int)t[i].bus);
        EXPECT_EQ_INT((int)mm_bus_of(t[i].base + t[i].size - 1u), (int)t[i].bus);
    }
}

TEST(enable_bits_are_unique_within_a_register)
{
    size_t n = 0;
    const mm_periph_t *t = mm_periph_table(&n);
    for (size_t i = 0; i < n; i++) {
        if (t[i].enr == NULL) {
            EXPECT_EQ_INT(-1, t[i].en_bit);
            continue;
        }
        EXPECT_TRUE(t[i].en_bit >= 0 && t[i].en_bit <= 31);
        for (size_t j = i + 1u; j < n; j++) {
            if (t[j].enr != NULL && strcmp(t[i].enr, t[j].enr) == 0) {
                EXPECT_TRUE(t[i].en_bit != t[j].en_bit);
            }
        }
    }
}

int main(void)
{
    RUN_TEST(arch_regions_tile_the_whole_address_space);
    RUN_TEST(arch_region_boundaries);
    RUN_TEST(default_execute_never_regions);
    RUN_TEST(device_memories);
    RUN_TEST(peripheral_lookup);
    RUN_TEST(peripheral_table_is_sorted_and_non_overlapping);
    RUN_TEST(table_bus_agrees_with_address_ranges);
    RUN_TEST(enable_bits_are_unique_within_a_register);
    return UTEST_REPORT();
}
