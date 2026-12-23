/* startup.c - STARTER. It compiles and links; it does not bring up a C environment.
 *
 * Your job (see ../lab.md): a complete vector table for the exceptions the test uses, weak
 * default handlers, and a Reset_Handler that makes main() see a correct .data and .bss.
 */
#include <stdint.h>
#include "lab.h"

int  main(void);
void Reset_Handler(void);
void Default_Handler(void);

typedef void (*vector_t)(void);

/* TODO(lab): word 0 must be the initial stack pointer; the table needs all 16 system entries
 * and the device interrupts the test uses; it must end up where the core looks for it. */
__attribute__((section(".isr_vector")))
const vector_t g_vectors[2] = {
    0,
    Reset_Handler,
};

void Reset_Handler(void)
{
    /* TODO(lab): nothing has prepared RAM for C yet. */
    (void)main();
    for (;;) { }
}

void Default_Handler(void)
{
    lab_unhandled();            /* keep this call: the test uses it to see what arrived here */
    for (;;) { }
}
