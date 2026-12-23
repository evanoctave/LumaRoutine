/*
 * ckd_demo.c - C23 checked arithmetic. Needs <stdckdint.h> (Clang 18 and
 * GCC 14 ship it, GCC 13 does not): make c23 CC=clang
 */
#include <stdckdint.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    int32_t sum;
    bool overflowed = ckd_add(&sum, INT32_MAX, 1);
    printf("ckd_add(INT32_MAX, 1): overflowed=%d wrapped=%d\n", overflowed, (int)sum);
    return 0;
}
