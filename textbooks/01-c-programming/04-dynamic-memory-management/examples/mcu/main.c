/**
 * @file main.c
 * @brief Where the heap lives on a microcontroller, and what stops it reaching the stack.
 *
 * Allocates 4 KiB blocks from newlib's malloc until it refuses, printing the heap break
 * after each one. Runs on QEMU lm3s6965evb (Cortex-M3, 64 KiB RAM):  make run
 * With the naive _sbrk (make run-unchecked) the loop instead shows the break passing the
 * stack pointer.
 */
#include "semihost.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

extern uint8_t _end, _stack_limit, _estack;
void *_sbrk(ptrdiff_t increment);

static void show(const char *label, uint32_t value)
{
    sh_puts(label);
    sh_hex(value);
    sh_puts("\n");
}

int main(void)
{
    volatile uint8_t marker = 0; /* a local variable: its address is (almost) the SP */
    uint32_t sp = (uint32_t)(uintptr_t)&marker;

    show("_end          heap starts here       = ", (uint32_t)(uintptr_t)&_end);
    show("_stack_limit  heap must stop here    = ", (uint32_t)(uintptr_t)&_stack_limit);
    show("&marker       stack pointer (approx) = ", sp);
    show("_estack       top of RAM             = ", (uint32_t)(uintptr_t)&_estack);
    sh_puts("\n");

    for (uint32_t i = 1; i <= 32u; i++) {
        void *block = malloc(4096);
        uint32_t brk = (uint32_t)(uintptr_t)_sbrk(0); /* _sbrk(0): read the break */

        sh_puts("malloc(4096) #");
        sh_dec(i);
        sh_puts(i < 10u ? "  -> " : " -> ");
        if (block == NULL) {
            sh_puts("NULL        heap break stays at ");
            sh_hex(brk);
            sh_puts("\n\nmalloc reported failure: the firmware can handle it.\n");
            return 0;
        }
        sh_hex((uint32_t)(uintptr_t)block);
        sh_puts("  heap break = ");
        sh_hex(brk);
        sh_puts("\n");

        if (brk > sp) {
            sh_puts("\nCOLLISION: the heap break is above the stack pointer. malloc "
                    "returned non-NULL,\nbut that block and the live stack are now the "
                    "same bytes.\n");
            return 0;
        }
    }
    return 0;
}
