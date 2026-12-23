#include <stdio.h>

#include "counter.h"

int main(void)
{
    const unsigned a = counter_next_id();
    const unsigned b = counter_next_id();
    counter_add(5u);
    counter_add(7u);
    printf("ids: %u %u, total: %u\n", a, b, counter_total);
    return 0;
}
