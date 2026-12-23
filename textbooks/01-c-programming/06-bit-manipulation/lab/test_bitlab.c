/* Acceptance tests. You do not need to edit this file. */
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "bitlab.h"

static int failures;       /* total failed checks */
static int reported;       /* failures printed in the current group */

#define CHECK(cond)                                                  \
    do {                                                             \
        if (!(cond)) {                                               \
            failures++;                                              \
            if (reported++ < 3) {                                    \
                printf("    line %d: %s\n", __LINE__, #cond);        \
            }                                                        \
        }                                                            \
    } while (0)

static uint32_t seed = 0x1234ABCDu;

static uint32_t rnd(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static unsigned bit(uint32_t x, unsigned i) { return (x >> i) & 1u; }

static void one_utility(uint32_t x)
{
    unsigned run = 0, best = 0, rises = 0;
    int high = -1;
    for (unsigned i = 0; i < 32u; i++) {
        run = bit(x, i) ? run + 1u : 0u;
        best = run > best ? run : best;
        if (bit(x, i)) {
            high = (int)i;
            rises += (i == 0u || !bit(x, i - 1u)) ? 1u : 0u;
        }
    }
    CHECK(bl_longest_run(x) == best);
    CHECK(bl_highest_set(x) == high);
    CHECK(bl_is_contiguous_mask(x) == (rises == 1u));
    uint32_t swapped = 0;
    for (unsigned i = 0; i < 32u; i++) {
        swapped |= (uint32_t)bit(x, i) << (i ^ 4u);
    }
    CHECK(bl_swap_nibbles(x) == swapped);
}

static void test_utilities(void)
{
    one_utility(0u);
    one_utility(UINT32_MAX);
    for (unsigned lo = 0; lo < 32u; lo++) {
        for (unsigned hi = lo; hi < 32u; hi++) {
            uint32_t m = (UINT32_MAX >> (31u - hi)) & (UINT32_MAX << lo);
            one_utility(m);
        }
    }
    for (int i = 0; i < 5000; i++) {
        one_utility(rnd());
    }
}

static void test_sign_extend(void)
{
    CHECK(bl_sign_extend(0xFFu, 8u) == -1);
    CHECK(bl_sign_extend(0x80u, 8u) == -128);
    CHECK(bl_sign_extend(0x7Fu, 8u) == 127);
    CHECK(bl_sign_extend(0xFFFFFF05u, 8u) == 5);
    CHECK(bl_sign_extend(1u, 1u) == -1);
    CHECK(bl_sign_extend(0x800u, 12u) == -2048);
    CHECK(bl_sign_extend(0x80000000u, 32u) == INT32_MIN);
    CHECK(bl_sign_extend(0x7FFFFFFFu, 32u) == INT32_MAX);
    CHECK(bl_sign_extend(UINT32_MAX, 32u) == -1);
    CHECK(bl_sign_extend(5u, 0u) == 0 && bl_sign_extend(5u, 33u) == 0);
}

static void test_layout(void)
{
    const bl_field good[] = {{0u, 4u, false}, {4u, 12u, true}, {31u, 1u, false}};
    const bl_field whole[] = {{0u, 32u, true}};
    const bl_field zero[] = {{3u, 0u, false}};
    const bl_field past[] = {{28u, 5u, false}};
    const bl_field huge_pos[] = {{UINT32_MAX, 2u, false}};
    const bl_field huge_width[] = {{2u, UINT32_MAX, false}};
    const bl_field clash[] = {{0u, 4u, false}, {8u, 4u, false}, {3u, 2u, false}};
    CHECK(bl_layout_check(good, 3) == BL_OK);
    CHECK(bl_layout_check(whole, 1) == BL_OK);
    CHECK(bl_layout_check(NULL, 0) == BL_OK);
    CHECK(bl_layout_check(NULL, 2) == BL_ERR_ARG);
    CHECK(bl_layout_check(zero, 1) == BL_ERR_LAYOUT);
    CHECK(bl_layout_check(past, 1) == BL_ERR_LAYOUT);
    CHECK(bl_layout_check(huge_pos, 1) == BL_ERR_LAYOUT);
    CHECK(bl_layout_check(huge_width, 1) == BL_ERR_LAYOUT);
    CHECK(bl_layout_check(clash, 3) == BL_ERR_LAYOUT);
}

static void test_pack(void)
{
    const bl_field f[] = {{0u, 3u, false}, {4u, 6u, true}, {16u, 12u, false}};
    int64_t in[] = {5, -7, 0xABC};
    int64_t out[3] = {0, 0, 0};
    uint32_t word = 0xF000FC08u;          /* bits 3,10..15,28..31 are foreign */
    CHECK(bl_pack(f, 3, in, &word) == BL_OK);
    CHECK(word == 0xFABCFF9Du);
    CHECK(bl_unpack(f, 3, word, out) == BL_OK);
    CHECK(out[0] == 5 && out[1] == -7 && out[2] == 0xABC);

    const int64_t bad[][3] = {
        {8, 0, 0}, {-1, 0, 0}, {0, 32, 0}, {0, -33, 0}, {1, 1, 4096}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        uint32_t before = word;
        CHECK(bl_pack(f, 3, bad[i], &word) == BL_ERR_RANGE);
        CHECK(word == before);
    }
    const int64_t edges[] = {7, -32, 4095};
    CHECK(bl_pack(f, 3, edges, &word) == BL_OK);
    CHECK(bl_unpack(f, 3, word, out) == BL_OK);
    CHECK(out[0] == 7 && out[1] == -32 && out[2] == 4095);

    const bl_field u32[] = {{0u, 32u, false}};
    const bl_field s32[] = {{0u, 32u, true}};
    int64_t v = 4294967295LL;
    CHECK(bl_pack(u32, 1, &v, &word) == BL_OK && word == UINT32_MAX);
    CHECK(bl_pack(s32, 1, &v, &word) == BL_ERR_RANGE);
    v = INT32_MIN;
    CHECK(bl_pack(s32, 1, &v, &word) == BL_OK && word == 0x80000000u);
    CHECK(bl_unpack(s32, 1, word, out) == BL_OK && out[0] == INT32_MIN);
    CHECK(bl_pack(f, 3, NULL, &word) == BL_ERR_ARG);
    CHECK(bl_pack(f, 3, in, NULL) == BL_ERR_ARG);
    CHECK(bl_unpack(f, 3, word, NULL) == BL_ERR_ARG);
}

static void test_rmw(void)
{
    /* bits 0..3 are w1c flags; bits 4..31 are ordinary */
    CHECK(bl_rmw_value(0x0000003Fu, 0xFu, 0x30u, 0x40u) == 0x00000040u);
    CHECK(bl_rmw_value(0x0000010Fu, 0xFu, 0u, 0u) == 0x00000100u);
    CHECK(bl_rmw_value(0x0000010Fu, 0xFu, 0u, 0x2u) == 0x00000102u);
    CHECK(bl_rmw_value(0xFFFFFFFFu, 0xFu, 0xFF00u, 0x1200u) == 0xFFFF12F0u);
}

static void test_bitwriter(void)
{
    uint8_t buf[6];
    bl_bitwriter w;
    memset(buf, 0xEE, sizeof buf);
    bl_bw_init(&w, buf, 4);
    CHECK(bl_bw_put(&w, 0x5u, 3u));           /* 101 */
    CHECK(buf[0] == 0xA0u && buf[1] == 0xEEu);
    CHECK(bl_bw_put(&w, 0x1FFu, 9u));         /* 1 1111 1111 */
    CHECK(buf[0] == 0xBFu && buf[1] == 0xF0u && buf[2] == 0xEEu);
    CHECK(!bl_bw_put(&w, 4u, 2u));            /* does not fit 2 bits */
    CHECK(!bl_bw_put(&w, 0u, 0u));
    CHECK(!bl_bw_put(&w, 0u, 33u));
    CHECK(!bl_bw_put(&w, 0u, 21u));           /* only 20 bits left */
    CHECK(w.nbits == 12u);
    CHECK(bl_bw_put(&w, 0xABCDEu, 20u));
    CHECK(buf[0] == 0xBFu && buf[1] == 0xFAu);
    CHECK(buf[2] == 0xBCu && buf[3] == 0xDEu);
    CHECK(buf[4] == 0xEEu && buf[5] == 0xEEu);
    CHECK(w.nbits == 32u && !bl_bw_put(&w, 0u, 1u));
    bl_bw_init(&w, buf, 4);
    CHECK(bl_bw_put(&w, 0x01234567u, 32u));
    CHECK(buf[0] == 0x01u && buf[1] == 0x23u && buf[2] == 0x45u &&
          buf[3] == 0x67u);
}

static void group(const char *name, void (*fn)(void))
{
    int before = failures;
    reported = 0;
    fn();
    printf("%-4s %s\n", failures == before ? "PASS" : "FAIL", name);
}

int main(void)
{
    group("A utilities", test_utilities);
    group("A sign extension", test_sign_extend);
    group("B layout check", test_layout);
    group("B pack/unpack", test_pack);
    group("B read-modify-write with w1c", test_rmw);
    group("C bit writer", test_bitwriter);
    printf("%d failed checks\n", failures);
    return failures == 0 ? 0 : 1;
}
