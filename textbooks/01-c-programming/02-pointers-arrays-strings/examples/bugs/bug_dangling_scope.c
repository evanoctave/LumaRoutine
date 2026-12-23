/*
 * bug_dangling_scope.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: `latest` keeps the address of `reading` after the block that owns `reading` has
 * ended. The object's lifetime is over; the pointer is dangling.
 * Expected AddressSanitizer report: stack-use-after-scope, READ of size 4.
 */
#include <stdio.h>

int main(int argc, char **argv)
{
    const int *latest = NULL;

    (void)argv;
    for (int i = 0; i < 3; i++) {
        int reading = 100 * (i + argc);
        latest      = &reading; /* address of a block-scoped object */
    }                           /* reading's lifetime ends here */

    printf("latest = %d\n", *latest); /* BUG: reads a dead object */
    return 0;
}
