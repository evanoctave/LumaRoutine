/* examples/diagnostics/bug_uninit.c - DELIBERATELY WRONG. Never built by "make all".
 *
 * Purpose: produce an uninitialised-variable diagnostic ("make diagnostics"). Reading 'sum'
 * before it has been given a value is a bug: the result is whatever the stack slot or
 * register happened to contain.
 */
#include <stdint.h>

uint32_t checksum(const uint8_t *data, uint32_t len)
{
    uint32_t sum; /* BUG: automatic variable with no initializer */

    for (uint32_t i = 0; i < len; i++) {
        sum += data[i];
    }
    return sum;
}
