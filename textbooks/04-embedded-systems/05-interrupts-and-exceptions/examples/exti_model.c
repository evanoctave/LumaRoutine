#include "exti_model.h"

void exti_route(exti_model_t *m, unsigned line, unsigned port)
{
    unsigned shift = 4u * (line % 4u);
    m->exticr[line / 4u] = (m->exticr[line / 4u] & ~(0xFu << shift)) | (port << shift);
}

void exti_pin(exti_model_t *m, unsigned port, unsigned pin, bool high)
{
    uint32_t bit = 1u << pin;
    bool was = (m->level[port] & bit) != 0u;
    m->level[port] = (uint16_t)(high ? (m->level[port] | bit) : (m->level[port] & ~bit));

    unsigned routed = (m->exticr[pin / 4u] >> (4u * (pin % 4u))) & 0xFu;
    bool rising = !was && high;
    bool falling = was && !high;
    if (routed == port && (m->imr & bit)
        && ((rising && (m->rtsr & bit)) || (falling && (m->ftsr & bit)))) {
        m->pr |= bit;
    }
}

void exti_write_pr(exti_model_t *m, uint32_t value)
{
    m->pr &= ~value;
}

int exti_irqn(unsigned line)
{
    if (line <= 4u) {
        return 6 + (int)line;          /* EXTI0_IRQn .. EXTI4_IRQn */
    }
    return (line <= 9u) ? 23 : 40;     /* EXTI9_5_IRQn, EXTI15_10_IRQn */
}
