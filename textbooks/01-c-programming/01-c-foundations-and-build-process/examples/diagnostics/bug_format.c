/* examples/diagnostics/bug_format.c - DELIBERATELY WRONG. Never built by "make all".
 *
 * Purpose: produce -Wformat diagnostics ("make diagnostics"). Every printf/scanf call below
 * would be undefined behaviour if executed, which is why this file is only syntax-checked.
 */
#include <stdint.h>
#include <stdio.h>

void report(uint64_t bytes_sent, double volts, const char *name)
{
    int retries;

    printf("sent %d bytes\n", bytes_sent);          /* BUG: %d given a 64-bit unsigned value */
    printf("size %d\n", sizeof bytes_sent);         /* BUG: sizeof yields size_t, needs %zu */
    printf("supply %d V\n", volts);                 /* BUG: %d given a double */
    printf("node %s has %d errors\n", name);        /* BUG: two conversions, one argument */
    scanf("%d", retries);                           /* BUG: scanf needs the ADDRESS, &retries */
}
