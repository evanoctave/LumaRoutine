#include "counter.h" /* lets the compiler check declaration against definition */

unsigned counter_total;            /* external linkage, static storage, zero  */
static unsigned add_calls = 100u;  /* internal linkage: private to this file  */

static unsigned saturating_add(unsigned a, unsigned b) /* internal linkage */
{
    const unsigned sum = a + b; /* no linkage: a local */
    return sum < a ? ~0u : sum;
}

unsigned counter_next_id(void)
{
    static unsigned id; /* no linkage, static storage: survives between calls */
    return ++id;
}

void counter_add(unsigned amount)
{
    add_calls++;
    counter_total = saturating_add(counter_total, amount);
}
