/* safe_math_demo.c - the helpers in safe_math.h, plus the builtins directly. */
#include <inttypes.h>
#include <stdio.h>

#include "safe_math.h"

int main(void)
{
    int32_t r = 0;
    printf("add_i32_portable(INT32_MAX, 1): %s\n",
           add_i32_portable(INT32_MAX, 1, &r) ? "ok" : "overflow");

    uint8_t small = 0;
    bool wrapped = __builtin_add_overflow(200, 100, &small);
    printf("200 + 100 into uint8_t: overflow=%d, stored=%u\n",
           wrapped, (unsigned)small);

    uint64_t wide = 0;
    wrapped = __builtin_mul_overflow((uint32_t)100000, (uint32_t)100000, &wide);
    printf("100000 * 100000 into uint64_t: overflow=%d, stored=%" PRIu64 "\n",
           wrapped, wide);

    printf("sat_add_i16(30000, 10000)   = %d\n", sat_add_i16(30000, 10000));
    printf("sat_add_i16(-30000, -10000) = %d\n", sat_add_i16(-30000, -10000));
    printf("sat_add_u32(UINT32_MAX - 1, 5) = %" PRIu32 "\n",
           sat_add_u32(UINT32_MAX - 1u, 5u));

    void *p = alloc_flex(8, SIZE_MAX / 4, 8);
    printf("alloc_flex(8, SIZE_MAX / 4, 8) = %s\n", p ? "block" : "NULL");
    free(p);
    return 0;
}
