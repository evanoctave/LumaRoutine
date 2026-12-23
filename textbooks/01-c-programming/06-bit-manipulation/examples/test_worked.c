/* Tests: the clever code is compared with obviously correct loops. */
#include <stdio.h>

#include "bitmap.h"
#include "bittricks.h"
#include "fieldlib.h"

static int failures;
static unsigned long checks;

#define CHECK(cond)                                                  \
    do {                                                             \
        checks++;                                                    \
        if (!(cond)) {                                               \
            failures++;                                              \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
        }                                                            \
    } while (0)

static uint32_t next_random(uint32_t *s)   /* xorshift32, fixed seed */
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

static void test_fields(void)
{
    uint32_t seed = 1u;
    for (unsigned pos = 0; pos < 32u; pos++) {
        for (unsigned width = 1; pos + width <= 32u; width++) {
            bf_field f = {(uint8_t)pos, (uint8_t)width};
            uint32_t word = next_random(&seed);
            uint32_t value = next_random(&seed) & bf_low_mask(width);
            uint32_t expect = word;
            for (unsigned i = 0; i < width; i++) {   /* bit-by-bit model */
                expect &= ~(UINT32_C(1) << (pos + i));
                expect |= ((value >> i) & 1u) << (pos + i);
            }
            CHECK(bf_set(&word, f, value));
            CHECK(word == expect);
            CHECK(bf_get(word, f) == value);
        }
    }
    uint32_t w = 0x12345678u;
    CHECK(!bf_set(&w, (bf_field){0u, 0u}, 0u));
    CHECK(!bf_set(&w, (bf_field){30u, 3u}, 0u));
    CHECK(!bf_set(&w, (bf_field){4u, 4u}, 16u));
    CHECK(w == 0x12345678u);
}

static void check_tricks(uint32_t x)
{
    unsigned ones = 0, low = 32, high = 32;
    uint32_t rev = 0;
    for (unsigned i = 0; i < 32u; i++) {
        unsigned b = (x >> i) & 1u;
        ones += b;
        rev |= (uint32_t)b << (31u - i);
        if (b != 0u) {
            if (low == 32u) {
                low = i;
            }
            high = 31u - i;
        }
    }
    CHECK(popcount32(x) == ones);
    CHECK(ctz32(x) == low);
    CHECK(clz32(x) == high);
    CHECK(parity32(x) == (ones & 1u));
    CHECK(bitrev32(x) == rev);
    CHECK(gray_decode(gray_encode(x)) == x);
    CHECK(bswap32(bswap32(x)) == x);
    CHECK(rotr32(rotl32(x, x & 63u), x & 63u) == x);
}

static void test_tricks(void)
{
    uint32_t seed = 0xC0FFEEu;
    check_tricks(0u);
    check_tricks(UINT32_MAX);
    for (unsigned i = 0; i < 32u; i++) {
        check_tricks(UINT32_C(1) << i);
    }
    for (int i = 0; i < 20000; i++) {
        check_tricks(next_random(&seed));
    }
    CHECK(round_up_pow2(0u) == 1u && round_up_pow2(1u) == 1u);
    CHECK(round_up_pow2(17u) == 32u && round_up_pow2(32u) == 32u);
    CHECK(round_up_pow2(0x80000000u) == 0x80000000u);
    CHECK(round_up_pow2(0x80000001u) == 0u);
    CHECK(align_up(13u, 8u) == 16u && align_down(13u, 8u) == 8u);
}

static void test_bitmap(void)
{
    uint32_t storage[BITMAP_WORDS(70)];
    bitmap bm;
    bitmap_init(&bm, storage, 70);
    size_t id = 0;
    for (size_t i = 0; i < 70; i++) {
        CHECK(bitmap_alloc(&bm, &id) && id == i);
    }
    CHECK(!bitmap_alloc(&bm, &id));
    CHECK(bitmap_used(&bm) == 70);
    CHECK(bitmap_free(&bm, 64) && bitmap_free(&bm, 31));
    CHECK(!bitmap_free(&bm, 31) && !bitmap_free(&bm, 70));
    CHECK(bitmap_alloc(&bm, &id) && id == 31);
    CHECK(bitmap_alloc(&bm, &id) && id == 64);
    CHECK(!bitmap_test(&bm, 1000));
}

int main(void)
{
    test_fields();
    test_tricks();
    test_bitmap();
    printf("%lu checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
