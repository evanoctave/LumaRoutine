#include <assert.h>
#include <stdio.h>
#include "exti_model.h"

int main(void)
{
    exti_model_t m = {0};
    m.imr = m.ftsr = (1u << 13) | (1u << 11);
    exti_route(&m, 13, PORT_C);
    exti_route(&m, 11, PORT_B);
    assert(m.exticr[3] == 0x20u);            /* SYSCFG_EXTICR4_EXTI13_PC */

    /* Line 13 listens to port C only: PA13 cannot raise it. */
    exti_pin(&m, PORT_A, 13, true);
    exti_pin(&m, PORT_A, 13, false);
    assert(m.pr == 0u);

    /* Rising edge is not selected, falling edge is. */
    exti_pin(&m, PORT_C, 13, true);
    assert(m.pr == 0u);
    exti_pin(&m, PORT_C, 13, false);
    exti_pin(&m, PORT_B, 11, true);
    exti_pin(&m, PORT_B, 11, false);
    assert(m.pr == ((1u << 13) | (1u << 11)));
    assert(exti_irqn(13) == 40 && exti_irqn(11) == 40);
    printf("both lines pending : PR = 0x%04X, one shared IRQ %d\n", (unsigned)m.pr, exti_irqn(13));

    /* The bug: `PR |= bit` reads every pending bit and writes all of them back. */
    exti_model_t buggy = m;
    exti_write_pr(&buggy, buggy.pr | (1u << 13));
    printf("after PR |= bit13  : PR = 0x%04X  (line 11 event lost)\n", (unsigned)buggy.pr);
    assert(buggy.pr == 0u);

    exti_write_pr(&m, 1u << 13);
    printf("after PR  = bit13  : PR = 0x%04X  (line 11 still pending)\n", (unsigned)m.pr);
    assert(m.pr == (1u << 11));

    assert(exti_irqn(0) == 6 && exti_irqn(4) == 10 && exti_irqn(5) == 23 && exti_irqn(9) == 23);
    puts("exti_test: all assertions passed (host model, not hardware)");
    return 0;
}
