/** @file exti_model.h
 *  @brief Host MODEL of the STM32F4 EXTI routing and pending logic (not the hardware). */
#ifndef CH_EXTI_MODEL_H
#define CH_EXTI_MODEL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t exticr[4];     /* same field layout as SYSCFG->EXTICR: 4 bits per line */
    uint32_t imr, rtsr, ftsr;
    uint32_t pr;
    uint16_t level[3];      /* current pin levels of ports A, B, C */
} exti_model_t;

enum { PORT_A = 0, PORT_B = 1, PORT_C = 2 };

/** Select which port drives EXTI line `line` (0..15). */
void exti_route(exti_model_t *m, unsigned line, unsigned port);
/** Drive a pin. A selected edge on a routed, unmasked line sets its pending bit. */
void exti_pin(exti_model_t *m, unsigned port, unsigned pin, bool high);
/** Write to the pending register: each 1 clears that bit, each 0 leaves it (rc_w1). */
void exti_write_pr(exti_model_t *m, uint32_t value);
/** NVIC IRQ number that serves EXTI line `line`. */
int exti_irqn(unsigned line);

#endif /* CH_EXTI_MODEL_H */
