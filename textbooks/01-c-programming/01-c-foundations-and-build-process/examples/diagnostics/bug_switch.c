/* examples/diagnostics/bug_switch.c - DELIBERATELY WRONG. Never built by "make all".
 *
 * Purpose: produce -Wimplicit-fallthrough and -Wsign-compare diagnostics ("make diagnostics").
 * GCC enables -Wimplicit-fallthrough with -Wextra; Clang needs the flag named explicitly, which
 * is why the Makefile passes it.
 */
#include <stdint.h>

enum cmd { CMD_STOP, CMD_START, CMD_RESET };

int handle(enum cmd c, int speed, unsigned limit)
{
    int result = 0;

    switch (c) {
    case CMD_STOP:
        result = 0;
        break;
    case CMD_START:
        result = speed; /* BUG: no break, execution continues into CMD_RESET */
    case CMD_RESET:
        result = -1;
        break;
    }
    /* BUG: speed is converted to unsigned for the comparison, so -1 becomes a huge number. */
    if (speed < limit) {
        result++;
    }
    return result;
}
