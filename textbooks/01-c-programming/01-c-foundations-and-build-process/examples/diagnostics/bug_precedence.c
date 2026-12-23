/* examples/diagnostics/bug_precedence.c - DELIBERATELY WRONG. Never built by "make all".
 *
 * Purpose: produce -Wparentheses diagnostics to practise reading them ("make diagnostics").
 * The code is only syntax-checked, never run.
 */
#include <stdint.h>

#define STATUS_READY 0x04u

int ready_to_send(uint8_t status, int retries)
{
    /* BUG 1: == binds tighter than &, so this tests status & (STATUS_READY == 0). */
    if (status & STATUS_READY == 0) {
        return 0;
    }
    /* BUG 2: assignment where a comparison was meant; the condition is always true. */
    if (retries = 3) {
        return 0;
    }
    return 1;
}
