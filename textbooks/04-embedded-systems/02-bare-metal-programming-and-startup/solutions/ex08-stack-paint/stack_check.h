/* stack_check.h - SOLUTION to exercise 8: stack high-water measurement. */
#ifndef STACK_CHECK_H
#define STACK_CHECK_H

#include <stdint.h>

#define STACK_PAINT 0xDEADBEEFu

/** Bytes of stack that have ever been written since reset (deepest use so far). */
uint32_t stack_high_water(void);

/** Size of the stack region reserved by the linker script, in bytes. */
uint32_t stack_size(void);

#endif /* STACK_CHECK_H */
