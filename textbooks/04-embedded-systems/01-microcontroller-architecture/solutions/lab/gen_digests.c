/* Prints the digest table rows for lab/test_facts.c from the reference facts.h.
 * Run `make digests` here after changing a fact, then paste the output into the test. */
#include <stdio.h>
#include "facts.h"
#include "fact_digest.h"

#define ROW(n, name) \
    printf("    { %2uu, %-26s %-25s 0x%08lXu },\n", (unsigned)(n), "\"" #name "\",", #name ",", \
           (unsigned long)fact_digest((n), (name)))

int main(void)
{
    ROW(1, FACT_USART2_BASE);
    ROW(2, FACT_USART2_ENR_ADDR);
    ROW(3, FACT_USART2_EN_BIT);
    ROW(4, FACT_LD2_ODR_ADDR);
    ROW(5, FACT_B1_IDR_ADDR);
    ROW(6, FACT_B1_PORT_EN_BIT);
    ROW(7, FACT_B1_EXTI_IRQN);
    ROW(8, FACT_USART2_VECTOR_ADDR);
    ROW(9, FACT_INITIAL_SP);
    ROW(10, FACT_FLASH_LAST_BYTE);
    ROW(11, FACT_CPUID_ADDR);
    ROW(12, FACT_NVIC_PRIO_BITS);
    ROW(13, FACT_SPI1_BUS);
    ROW(14, FACT_HIGHEST_IRQN);
    return 0;
}
