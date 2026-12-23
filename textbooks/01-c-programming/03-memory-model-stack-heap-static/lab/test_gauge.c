/*
 * test_gauge.c - acceptance tests for stackgauge. Do not edit; make these pass.
 *
 * The "stack" is a plain array with a guard band on each side, so that a write outside the
 * region is detected by the test rather than by luck.
 */
#include <string.h>

#include "stackgauge.h"
#include "utest.h"

#define GUARD 32u
#define REGION 256u
#define GUARD_BYTE 0x3Cu

static uint8_t arena[GUARD + REGION + GUARD];
static uint8_t *const region = &arena[GUARD];

static void arena_reset(uint8_t fill)
{
    memset(arena, GUARD_BYTE, sizeof arena);
    memset(region, fill, REGION);
}

static int guards_intact(void)
{
    size_t i;

    for (i = 0; i < GUARD; i++) {
        if (arena[i] != GUARD_BYTE || arena[GUARD + REGION + i] != GUARD_BYTE) {
            return 0;
        }
    }
    return 1;
}

static size_t count_equal(const uint8_t *p, size_t n, uint8_t value)
{
    size_t i;
    size_t count = 0;

    for (i = 0; i < n; i++) {
        if (p[i] == value) {
            count++;
        }
    }
    return count;
}

/* Pretend the program used the top `bytes` of the stack: write non-paint data there. */
static void simulate_use(size_t bytes)
{
    memset(region + REGION - bytes, 0x11, bytes);
}

static sg_stack_t fresh_painted_stack(void)
{
    sg_stack_t s = {NULL, 0};

    arena_reset(0x00);
    (void)sg_init(&s, region, REGION);
    sg_paint(&s, region + REGION);
    return s;
}

TEST(init_accepts_a_valid_region)
{
    sg_stack_t s = {NULL, 0};

    arena_reset(0x77);
    EXPECT_EQ_INT(SG_OK, sg_init(&s, region, REGION));
    EXPECT_EQ_PTR(region, s.lo);
    EXPECT_EQ_UINT(REGION, s.size);
    EXPECT_EQ_UINT(REGION, count_equal(region, REGION, 0x77)); /* init must not write */
    EXPECT_EQ_INT(SG_OK, sg_init(&s, region, SG_MIN_SIZE));
    EXPECT_EQ_UINT(SG_MIN_SIZE, s.size);
}

TEST(init_rejects_bad_arguments_and_leaves_s_alone)
{
    uint8_t other[64];
    sg_stack_t s = {other, 64};

    EXPECT_EQ_INT(SG_ERR_ARG, sg_init(NULL, region, REGION));
    EXPECT_EQ_INT(SG_ERR_ARG, sg_init(&s, NULL, REGION));
    EXPECT_EQ_INT(SG_ERR_ARG, sg_init(&s, region, SG_MIN_SIZE - 1u));
    EXPECT_EQ_INT(SG_ERR_ARG, sg_init(&s, region, 0));
    EXPECT_EQ_PTR(other, s.lo);
    EXPECT_EQ_UINT(64, s.size);
}

TEST(paint_fills_the_whole_region_when_sp_is_the_top)
{
    sg_stack_t s = {NULL, 0};

    arena_reset(0x00);
    ASSERT_EQ_INT(SG_OK, sg_init(&s, region, REGION));
    sg_paint(&s, region + REGION);
    EXPECT_EQ_UINT(REGION, count_equal(region, REGION, SG_PAINT_BYTE));
    EXPECT_TRUE(guards_intact());
}

TEST(paint_does_not_touch_live_frames)
{
    sg_stack_t s = {NULL, 0};

    arena_reset(0x11); /* the whole region looks "in use" */
    ASSERT_EQ_INT(SG_OK, sg_init(&s, region, REGION));
    sg_paint(&s, region + 100); /* SP is 100 bytes above lo: 156 bytes are live */
    EXPECT_EQ_UINT(100, count_equal(region, 100, SG_PAINT_BYTE));
    EXPECT_EQ_UINT(REGION - 100u, count_equal(region + 100, REGION - 100u, 0x11));
    EXPECT_TRUE(guards_intact());
}

TEST(paint_clamps_sp_to_the_region)
{
    sg_stack_t s = {NULL, 0};

    arena_reset(0x11);
    ASSERT_EQ_INT(SG_OK, sg_init(&s, region, REGION));
    sg_paint(&s, region); /* SP at lo: nothing is free */
    EXPECT_EQ_UINT(REGION, count_equal(region, REGION, 0x11));
    sg_paint(&s, arena); /* SP below lo: still nothing to paint */
    EXPECT_EQ_UINT(REGION, count_equal(region, REGION, 0x11));
    EXPECT_TRUE(guards_intact());

    sg_paint(&s, arena + sizeof arena); /* SP above the top: paint the region, no more */
    EXPECT_EQ_UINT(REGION, count_equal(region, REGION, SG_PAINT_BYTE));
    EXPECT_TRUE(guards_intact());
}

TEST(null_arguments_are_harmless)
{
    sg_stack_t s = fresh_painted_stack();

    sg_paint(NULL, region);
    sg_paint(&s, NULL);
    EXPECT_EQ_UINT(REGION, count_equal(region, REGION, SG_PAINT_BYTE));
    EXPECT_EQ_UINT(0, sg_high_water(NULL));
    EXPECT_EQ_UINT(0, sg_headroom(NULL));
    EXPECT_EQ_INT(SG_ERR_ARG, sg_check(NULL, 0));
}

TEST(high_water_is_zero_on_a_fresh_stack)
{
    sg_stack_t s = fresh_painted_stack();

    EXPECT_EQ_UINT(0, sg_high_water(&s));
    EXPECT_EQ_UINT(REGION, sg_headroom(&s));
}

TEST(high_water_tracks_the_deepest_use)
{
    sg_stack_t s = fresh_painted_stack();

    simulate_use(1);
    EXPECT_EQ_UINT(1, sg_high_water(&s));
    simulate_use(40);
    EXPECT_EQ_UINT(40, sg_high_water(&s));
    simulate_use(8); /* a shallower call afterwards must not lower the mark */
    EXPECT_EQ_UINT(40, sg_high_water(&s));
    EXPECT_EQ_UINT(REGION - 40u, sg_headroom(&s));
    simulate_use(REGION - 1u);
    EXPECT_EQ_UINT(REGION - 1u, sg_high_water(&s));
    EXPECT_EQ_UINT(1, sg_headroom(&s));
}

/* A deep frame often contains bytes it never writes (an uninitialised buffer, padding).
 * Those bytes keep their paint although the stack pointer went past them. The deepest
 * WRITTEN byte is what counts, so the answer here is 200, not 16. */
TEST(high_water_sees_past_unwritten_gaps)
{
    sg_stack_t s = fresh_painted_stack();

    simulate_use(16);                           /* shallow frames, fully written       */
    memset(region + REGION - 200u, 0x22, 8);    /* 8 bytes written 200 bytes deep      */
    EXPECT_EQ_UINT(200, sg_high_water(&s));
    EXPECT_EQ_UINT(REGION - 200u, sg_headroom(&s));
}

/* Known limit of the technique, fixed by the contract: data that happens to equal the
 * paint byte at the deepest point is indistinguishable from paint. */
TEST(high_water_underestimates_when_data_equals_paint)
{
    sg_stack_t s = fresh_painted_stack();

    simulate_use(64);
    memset(region + REGION - 64u, SG_PAINT_BYTE, 4); /* deepest 4 bytes "look unused" */
    EXPECT_EQ_UINT(60, sg_high_water(&s));
}

TEST(high_water_is_the_full_size_after_an_overflow)
{
    sg_stack_t s = fresh_painted_stack();

    region[0] = 0x00; /* the lowest byte was overwritten */
    EXPECT_EQ_UINT(REGION, sg_high_water(&s));
    EXPECT_EQ_UINT(0, sg_headroom(&s));
}

TEST(repainting_below_sp_resets_the_mark)
{
    sg_stack_t s = fresh_painted_stack();

    simulate_use(120);
    EXPECT_EQ_UINT(120, sg_high_water(&s));
    sg_paint(&s, region + REGION - 24u); /* now only 24 bytes are live */
    EXPECT_EQ_UINT(24, sg_high_water(&s));
    EXPECT_EQ_UINT(24, count_equal(region + REGION - 24u, 24, 0x11));
}

TEST(check_classifies_headroom)
{
    sg_stack_t s = fresh_painted_stack();

    EXPECT_EQ_INT(SG_OK, sg_check(&s, 64));
    EXPECT_EQ_INT(SG_OK, sg_check(&s, REGION)); /* headroom == margin is still OK */
    simulate_use(REGION - 64u);
    EXPECT_EQ_INT(SG_OK, sg_check(&s, 64));
    simulate_use(REGION - 63u);
    EXPECT_EQ_INT(SG_LOW, sg_check(&s, 64));
    EXPECT_EQ_INT(SG_OK, sg_check(&s, 0));
    simulate_use(REGION);
    EXPECT_EQ_INT(SG_OVERFLOW, sg_check(&s, 64));
    EXPECT_EQ_INT(SG_OVERFLOW, sg_check(&s, 0)); /* zero headroom is never OK */
}

int main(void)
{
    RUN_TEST(init_accepts_a_valid_region);
    RUN_TEST(init_rejects_bad_arguments_and_leaves_s_alone);
    RUN_TEST(paint_fills_the_whole_region_when_sp_is_the_top);
    RUN_TEST(paint_does_not_touch_live_frames);
    RUN_TEST(paint_clamps_sp_to_the_region);
    RUN_TEST(null_arguments_are_harmless);
    RUN_TEST(high_water_is_zero_on_a_fresh_stack);
    RUN_TEST(high_water_tracks_the_deepest_use);
    RUN_TEST(high_water_sees_past_unwritten_gaps);
    RUN_TEST(high_water_underestimates_when_data_equals_paint);
    RUN_TEST(high_water_is_the_full_size_after_an_overflow);
    RUN_TEST(repainting_below_sp_resets_the_mark);
    RUN_TEST(check_classifies_headroom);
    return UTEST_REPORT();
}
