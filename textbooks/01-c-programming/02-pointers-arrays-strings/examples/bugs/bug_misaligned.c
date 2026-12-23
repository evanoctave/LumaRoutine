/*
 * bug_misaligned.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: a byte buffer is reinterpreted as uint32_t at an odd offset. The conversion itself
 * is undefined when the address is not suitably aligned (C11 6.3.2.3p7), and reading a
 * char array through a uint32_t lvalue also breaks the aliasing rule (6.5p7).
 * x86-64 and Cortex-M4 happen to execute the load; a Cortex-M0 takes a HardFault.
 * Expected UndefinedBehaviorSanitizer report: load of misaligned address ... for type
 * 'const uint32_t', which requires 4 byte alignment.
 */
#include <stdint.h>
#include <stdio.h>

static uint32_t read_value(const unsigned char *packet)
{
    const uint32_t *field = (const uint32_t *)(packet + 1); /* BUG: misaligned */

    return *field;
}

int main(void)
{
    /* Wrapped in a union so that the buffer itself starts at a 4-byte boundary and
     * `packet + 1` is guaranteed to be misaligned on every platform. */
    static const union {
        uint32_t      force_alignment;
        unsigned char bytes[8];
    } rx = {.bytes = {0x07, 0x78, 0x56, 0x34, 0x12, 0x00, 0x00, 0x00}};

    printf("value = 0x%08x\n", (unsigned)read_value(rx.bytes));
    return 0;
}
