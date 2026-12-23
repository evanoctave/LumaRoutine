/* Lab 4.01, Part A - checks facts.h without revealing the answers. Do not edit.
 *
 * Each fact is hashed together with its number (FNV-1a, 32 bit) and compared with a stored
 * digest. The digests were generated from the reference solution by `make digests` in
 * solutions/lab/.
 */
#include "utest.h"
#include <facts.h>   /* angle brackets on purpose: found through -I, so that solutions/lab can
                        substitute its own facts.h for the one next to this file */
#include "fact_digest.h"

struct fact {
    unsigned    number;
    const char *name;
    uint32_t    value;
    uint32_t    digest;
};

static const struct fact k_facts[] = {
    {  1u, "FACT_USART2_BASE",        FACT_USART2_BASE,         0xEF0DA1DDu },
    {  2u, "FACT_USART2_ENR_ADDR",    FACT_USART2_ENR_ADDR,     0xD7A6FED2u },
    {  3u, "FACT_USART2_EN_BIT",      FACT_USART2_EN_BIT,       0x8CE0830Au },
    {  4u, "FACT_LD2_ODR_ADDR",       FACT_LD2_ODR_ADDR,        0x72FD951Cu },
    {  5u, "FACT_B1_IDR_ADDR",        FACT_B1_IDR_ADDR,         0x0DBB46B7u },
    {  6u, "FACT_B1_PORT_EN_BIT",     FACT_B1_PORT_EN_BIT,      0x541F0896u },
    {  7u, "FACT_B1_EXTI_IRQN",       FACT_B1_EXTI_IRQN,        0x8157ACDFu },
    {  8u, "FACT_USART2_VECTOR_ADDR", FACT_USART2_VECTOR_ADDR,  0x72EB7BF6u },
    {  9u, "FACT_INITIAL_SP",         FACT_INITIAL_SP,          0xA3EA2BCBu },
    { 10u, "FACT_FLASH_LAST_BYTE",    FACT_FLASH_LAST_BYTE,     0xA8CFBDA1u },
    { 11u, "FACT_CPUID_ADDR",         FACT_CPUID_ADDR,          0x669734DCu },
    { 12u, "FACT_NVIC_PRIO_BITS",     FACT_NVIC_PRIO_BITS,      0x4C8BD826u },
    { 13u, "FACT_SPI1_BUS",           FACT_SPI1_BUS,            0xF2DAA1C7u },
    { 14u, "FACT_HIGHEST_IRQN",       FACT_HIGHEST_IRQN,        0x8F23F2BCu },
};

TEST(every_fact_matches_its_digest)
{
    for (size_t i = 0; i < sizeof k_facts / sizeof k_facts[0]; i++) {
        const struct fact *f = &k_facts[i];
        if (f->value == LAB_TODO) {
            fprintf(stderr, "    F%02u %-24s not answered yet\n", f->number, f->name);
            EXPECT_TRUE(f->value != LAB_TODO);
        } else if (fact_digest(f->number, f->value) != f->digest) {
            fprintf(stderr, "    F%02u %-24s = 0x%08lX is wrong\n", f->number, f->name,
                    (unsigned long)f->value);
            EXPECT_TRUE(fact_digest(f->number, f->value) == f->digest);
        } else {
            EXPECT_TRUE(1);
        }
    }
}

int main(void)
{
    RUN_TEST(every_fact_matches_its_digest);
    return UTEST_REPORT();
}
