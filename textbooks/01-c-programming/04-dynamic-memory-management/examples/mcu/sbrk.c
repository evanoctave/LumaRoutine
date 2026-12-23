/**
 * @file sbrk.c
 * @brief _sbrk: the one function newlib's malloc needs from the platform.
 *
 * newlib's malloc knows nothing about the board. Whenever its free lists cannot satisfy a
 * request it calls _sbrk(n) to ask for n more bytes directly after the bytes it already
 * has. The "program break" is simply a pointer kept here; it starts at the linker symbol
 * _end (first byte after .bss) and only ever moves when malloc asks.
 *
 * Build with -DUNCHECKED_SBRK to get the naive version that many tutorials show: it never
 * refuses, so the heap silently grows into the stack.
 */
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

extern uint8_t _end;         /* linker script: end of .bss = start of heap */
extern uint8_t _stack_limit; /* linker script: _estack - _min_stack_size */

void *_sbrk(ptrdiff_t increment);

static uint8_t *heap_break = &_end;

void *_sbrk(ptrdiff_t increment)
{
    uint8_t *previous = heap_break;

#ifndef UNCHECKED_SBRK
    /* Compare as integers: the two symbols are not inside one C object. */
    uintptr_t limit = (uintptr_t)&_stack_limit;
    if (increment > 0 && (uintptr_t)increment > limit - (uintptr_t)previous) {
        errno = ENOMEM;
        return (void *)-1; /* the documented failure value; malloc turns it into NULL */
    }
#endif
    heap_break = previous + increment;
    return previous;
}
