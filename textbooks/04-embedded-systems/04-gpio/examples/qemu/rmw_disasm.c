/* Two ways to switch PA5 on, compiled for Cortex-M4 only so their instructions can be compared
 * (make disasm-rmw in examples/). Not linked into any program. */
#include "gpio_regs.h"

#define GPIOA ((gpio_regs_t *)GPIOA_BASE_ADDR)

void set_with_odr(void);
void set_with_bsrr(void);

void set_with_odr(void)  { GPIOA->ODR |= 1u << 5; }    /* load, OR, store: interruptible */
void set_with_bsrr(void) { GPIOA->BSRR = 1u << 5; }    /* one store */
