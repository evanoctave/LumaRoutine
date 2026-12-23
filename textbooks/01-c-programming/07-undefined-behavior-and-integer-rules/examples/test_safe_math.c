/*
 * test_safe_math.c - compare the helpers with a reference computed in int64_t
 * over every pair of boundary values.
 */
#include <stdio.h>

#include "safe_math.h"

static int failures;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            failures++;                                                \
        }                                                              \
    } while (0)

int main(void)
{
    const int32_t edge32[] = {INT32_MIN, INT32_MIN + 1, -2, -1, 0, 1, 2,
                              INT32_MAX - 1, INT32_MAX};
    const size_t n32 = sizeof edge32 / sizeof edge32[0];

    for (size_t i = 0; i < n32; i++) {
        for (size_t j = 0; j < n32; j++) {
            int64_t ref = (int64_t)edge32[i] + edge32[j];
            bool fits = ref >= INT32_MIN && ref <= INT32_MAX;
            int32_t got = 12345;
            bool ok = add_i32_portable(edge32[i], edge32[j], &got);
            CHECK(ok == fits);
            CHECK(got == (fits ? (int32_t)ref : 12345));
        }
    }

    for (int32_t a = INT16_MIN; a <= INT16_MAX; a += 257) {
        for (int32_t b = INT16_MIN; b <= INT16_MAX; b += 255) {
            int32_t ref = a + b;
            ref = ref > INT16_MAX ? INT16_MAX : ref;
            ref = ref < INT16_MIN ? INT16_MIN : ref;
            CHECK(sat_add_i16((int16_t)a, (int16_t)b) == ref);
        }
    }

    size_t out = 7;
    CHECK(mul_size_portable(0, SIZE_MAX, &out) && out == 0);
    CHECK(mul_size_portable(SIZE_MAX, 1, &out) && out == SIZE_MAX);
    CHECK(!mul_size_portable(SIZE_MAX / 2 + 1, 2, &out) && out == SIZE_MAX);

    CHECK(range_fits(0, 0, 0));
    CHECK(range_fits(4, 4, 8));
    CHECK(!range_fits(4, 5, 8));
    CHECK(!range_fits(9, 0, 8));
    CHECK(!range_fits(4, SIZE_MAX, 8));

    CHECK(sat_add_u32(1, 2) == 3);
    CHECK(sat_add_u32(UINT32_MAX, 1) == UINT32_MAX);

    CHECK(alloc_flex(1, SIZE_MAX, 1) == NULL);
    CHECK(alloc_flex(0, SIZE_MAX / 2 + 1, 2) == NULL);
    void *p = alloc_flex(8, 4, 4);
    CHECK(p != NULL);
    free(p);

    printf("test_safe_math: %s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
