/* Compile to assembly only (`make asm`); never executed. */
#include <stdatomic.h>
#include <stdint.h>

#define READY (1u << 0)

void wait_plain(const uint32_t *status)
{
    while ((*status & READY) == 0u) {
    }
}

void wait_volatile(const volatile uint32_t *status)
{
    while ((*status & READY) == 0u) {
    }
}

void store_twice_plain(uint32_t *reg)
{
    *reg = 1u;
    *reg = 0u;
}

void store_twice_volatile(volatile uint32_t *reg)
{
    *reg = 1u;
    *reg = 0u;
}

void count_volatile(volatile uint32_t *counter)
{
    (*counter)++;
}

void count_atomic(atomic_uint *counter)
{
    atomic_fetch_add(counter, 1u);
}
