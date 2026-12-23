/*
 * bug_off_by_one.c - DELIBERATELY BROKEN. Demonstrates undefined behaviour.
 *
 * Bug: the loop condition uses <= so the last iteration writes one element past the end.
 * Expected AddressSanitizer report: stack-buffer-overflow, WRITE of size 4.
 */
#include <stdio.h>

#define N 8

static void fill_squares(int *out, int count)
{
    for (int i = 0; i <= count; i++) { /* BUG: should be i < count */
        out[i] = i * i;
    }
}

int main(void)
{
    int squares[N];

    fill_squares(squares, N);
    printf("last = %d\n", squares[N - 1]);
    return 0;
}
