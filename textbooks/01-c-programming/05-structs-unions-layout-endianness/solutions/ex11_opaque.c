#include <assert.h>
#include <stdio.h>

#include "ex11_gate.h"

int main(void)
{
    static gate_storage mem;
    struct gate *g = gate_init(&mem, 20, 30);
    assert(g != NULL);
    assert(!gate_update(g, 25) && gate_update(g, 30) && gate_update(g, 25));
    assert(!gate_update(g, 20));
    assert(gate_init(&mem, 5, 4) == NULL);
    printf("ex11 ok\n");
    return 0;
}
