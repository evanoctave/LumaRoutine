/* examples/linkerr/dup_a.c - DELIBERATELY WRONG together with dup_b.c ("make link-errors").
 *
 * Purpose: produce a "multiple definition" LINK error. Each file compiles cleanly on its own;
 * the two external definitions of error_count only collide when the linker combines them.
 */
#include <stdio.h>

int error_count = 0; /* definition #1 */

void log_error(void);

int main(void)
{
    log_error();
    printf("%d\n", error_count);
    return 0;
}
