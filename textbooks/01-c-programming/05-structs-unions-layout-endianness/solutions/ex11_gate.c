#include "ex11_gate.h"

#include <stddef.h>

struct gate {
    int16_t low, high;
    bool on;
};

_Static_assert(sizeof(struct gate) <= sizeof(gate_storage), "grow GATE_STORAGE_SIZE");
_Static_assert(_Alignof(struct gate) <= _Alignof(gate_storage), "storage under-aligned");

struct gate *gate_init(gate_storage *mem, int16_t low, int16_t high)
{
    if (mem == NULL || low > high) {
        return NULL;
    }
    /* Caveat discussed in solutions.md: the storage's declared type is the
     * union, so strictly speaking this reuse is outside the effective-type
     * rules. Common in practice; keep all access inside this file. */
    struct gate *g = (struct gate *)(void *)mem;
    g->low = low;
    g->high = high;
    g->on = false;
    return g;
}

bool gate_update(struct gate *g, int16_t x)
{
    if (x >= g->high) {
        g->on = true;
    } else if (x <= g->low) {
        g->on = false;
    }
    return g->on;
}
