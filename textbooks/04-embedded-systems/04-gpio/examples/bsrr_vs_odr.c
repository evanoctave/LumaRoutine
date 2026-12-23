/* Worked example, part 1: why pins are set through BSRR and not with `ODR |= bit`.
 *
 * Host MODEL of an interrupt landing in the middle of a read-modify-write. On a Cortex-M the
 * statement `GPIOA->ODR |= 1u << 5;` compiles to three instructions (load, OR, store); an
 * interrupt may be taken between any two of them. Here the "interrupt" is an ordinary function
 * called at the exact point where it does the damage, which makes the bug deterministic.
 *
 * Scenario: main code switches PA5 on; an interrupt handler switches PA7 on.
 */
#include <stdio.h>

#include "gpio_fake.h"

typedef void (*isr_fn)(fake_gpio_t *port);

/* ---- variant 1: both sides use read-modify-write of ODR -------------------------------- */
static void isr_sets_pa7_rmw(fake_gpio_t *port)
{
    port->regs.ODR |= 1u << 7;
}

static void main_sets_pa5_rmw(fake_gpio_t *port, isr_fn interrupt_between_load_and_store)
{
    uint32_t tmp = port->regs.ODR;                 /* LDR  r3, [r2, #20]                     */
    if (interrupt_between_load_and_store != NULL) {
        interrupt_between_load_and_store(port);    /* <-- the interrupt is taken here         */
    }
    tmp |= 1u << 5;                                /* ORR  r3, r3, #32                        */
    port->regs.ODR = tmp;                          /* STR  r3, [r2, #20]  (stale copy + bit 5) */
}

/* ---- variant 2: both sides write BSRR ---------------------------------------------------- */
static void isr_sets_pa7_bsrr(fake_gpio_t *port)
{
    port->regs.BSRR = GPIO_BSRR_SET(7);
    fake_gpio_settle(port);                        /* the hardware applies it at once */
}

static void main_sets_pa5_bsrr(fake_gpio_t *port, isr_fn interrupt_before_store)
{
    if (interrupt_before_store != NULL) {
        interrupt_before_store(port);              /* there is no "between": one instruction  */
    }
    port->regs.BSRR = GPIO_BSRR_SET(5);            /* STR  r3, [r2, #24]                      */
    fake_gpio_settle(port);
}

static void report(const char *label, const fake_gpio_t *port)
{
    const unsigned odr = (unsigned)port->regs.ODR;
    printf("%-44s ODR = 0x%04X  PA5=%u PA7=%u  %s\n", label, odr, (odr >> 5) & 1u, (odr >> 7) & 1u,
           (odr == 0x00A0u) ? "ok" : "LOST UPDATE");
}

int main(void)
{
    fake_gpio_t port;

    fake_gpio_reset(&port, 'A');
    main_sets_pa5_rmw(&port, NULL);
    isr_sets_pa7_rmw(&port);
    report("ODR |= ..., interrupt after the statement:", &port);

    fake_gpio_reset(&port, 'A');
    main_sets_pa5_rmw(&port, isr_sets_pa7_rmw);
    report("ODR |= ..., interrupt between load and store:", &port);

    fake_gpio_reset(&port, 'A');
    main_sets_pa5_bsrr(&port, NULL);
    isr_sets_pa7_bsrr(&port);
    report("BSRR = ..., interrupt after the statement:", &port);

    fake_gpio_reset(&port, 'A');
    main_sets_pa5_bsrr(&port, isr_sets_pa7_bsrr);
    report("BSRR = ..., interrupt just before the store:", &port);

    return 0;
}
