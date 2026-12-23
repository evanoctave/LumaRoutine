/* host/bug_unaligned_overlay.c -- DELIBERATE UNDEFINED BEHAVIOUR, for demonstration only.
 *
 * Built and run only by `make ub-demo` (never by `make`, `make test` or `make run`).
 * It overlays a struct of uint32_t on an address that is not a multiple of 4. Converting
 * that pointer is undefined behaviour in C11 (6.3.2.3p7), and the access is too. On x86-64
 * and arm64 it usually "works", which is exactly why it survives until the code is ported
 * to a core or a memory region where it does not. UndefinedBehaviorSanitizer reports it.
 */
#include <stdint.h>
#include <stdio.h>

struct record {
    uint32_t id;
    uint32_t value;
};

int main(void)
{
    /* A 1-byte tag followed by a record, as it might arrive from a UART or a flash page. */
    static uint32_t storage[4] = { 0u, 0u, 0u, 0u };
    uint8_t *bytes = (uint8_t *)storage;
    const struct record *r;

    bytes[1] = 0x2Au; /* id = 42, little-endian, starting at byte offset 1 */

    r = (const struct record *)(const void *)(bytes + 1); /* BUG: misaligned overlay */
    printf("id = %lu\n", (unsigned long)r->id);            /* BUG: misaligned 32-bit load */
    return 0;
}
