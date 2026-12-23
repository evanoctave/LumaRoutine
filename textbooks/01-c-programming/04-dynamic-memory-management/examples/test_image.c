/**
 * @file test_image.c
 * @brief Leak and failure-path tests without any sanitizer: count allocations, then make
 *        each allocation fail in turn. Run with: make test
 */
#include "cnt_alloc.h"
#include "image.h"
#include "utest.h"

TEST(create_then_destroy_leaves_nothing_live)
{
    cnt_reset();
    struct image *img = NULL;
    ASSERT_EQ_INT(IMAGE_OK, image_create("probe", 4, 3, &img));
    ASSERT_NOT_NULL(img);
    EXPECT_EQ_INT(3, cnt_live()); /* struct + name + pixels */
    EXPECT_EQ_STR("probe", img->name);
    for (size_t i = 0; i < 12; i++) {
        EXPECT_EQ_UINT(0, img->pixels[i]); /* calloc zeroed them */
    }
    image_destroy(img);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(name_is_copied_not_borrowed)
{
    cnt_reset();
    char name[] = "first";
    struct image *img = NULL;
    ASSERT_EQ_INT(IMAGE_OK, image_create(name, 1, 1, &img));
    name[0] = 'X'; /* the caller reuses its buffer; the image must not notice */
    EXPECT_EQ_STR("first", img->name);
    image_destroy(img);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(bad_arguments_allocate_nothing)
{
    cnt_reset();
    struct image *img = (struct image *)&img; /* any non-NULL junk value */
    EXPECT_EQ_INT(IMAGE_ERR_ARG, image_create(NULL, 1, 1, &img));
    EXPECT_NULL(img);
    EXPECT_EQ_INT(IMAGE_ERR_ARG, image_create("x", 0, 1, &img));
    EXPECT_EQ_INT(IMAGE_ERR_ARG, image_create("x", 1, 1, NULL));
    EXPECT_EQ_INT(IMAGE_ERR_RANGE, image_create("x", SIZE_MAX / 2u, 3, &img));
    EXPECT_EQ_INT(0, cnt_attempts());
    EXPECT_EQ_INT(0, cnt_live());
}

/* The important one: for every allocation the function makes, fail exactly that one and
 * prove the function reports the error, hands back NULL and frees what it already had. */
TEST(every_allocation_failure_is_cleaned_up)
{
    cnt_reset();
    struct image *img = NULL;
    ASSERT_EQ_INT(IMAGE_OK, image_create("ok", 8, 8, &img));
    long allocations = cnt_attempts(); /* how many attempts a success needs */
    image_destroy(img);
    ASSERT_EQ_INT(3, allocations);

    for (long nth = 0; nth < allocations; nth++) {
        cnt_reset();
        cnt_fail_after(nth); /* nth attempt (0-based) and later ones return NULL */
        img = (struct image *)&img;
        EXPECT_EQ_INT(IMAGE_ERR_NOMEM, image_create("ok", 8, 8, &img));
        EXPECT_NULL(img);
        EXPECT_EQ_INT(0, cnt_live()); /* the cleanup path released the partial object */
    }
}

TEST(destroy_null_is_a_no_op)
{
    cnt_reset();
    image_destroy(NULL);
    EXPECT_EQ_INT(0, cnt_live());
}

TEST(describe_uses_the_callers_buffer)
{
    cnt_reset();
    struct image *img = NULL;
    ASSERT_EQ_INT(IMAGE_OK, image_create("cam0", 640, 480, &img));
    long before = cnt_attempts();

    char big[64];
    int need = image_describe(img, big, sizeof big);
    EXPECT_EQ_STR("cam0: 640x480, 307200 bytes", big);
    EXPECT_EQ_INT((int)strlen(big), need);

    char small[8];
    EXPECT_EQ_INT(need, image_describe(img, small, sizeof small)); /* reports full length */
    EXPECT_EQ_STR("cam0: 6", small);                               /* truncated, terminated */
    EXPECT_EQ_INT(need, image_describe(img, NULL, 0));             /* size query */

    EXPECT_EQ_INT(before, cnt_attempts()); /* caller-allocates: no allocation happened */
    image_destroy(img);
    EXPECT_EQ_INT(0, cnt_live());
}

int main(void)
{
    RUN_TEST(create_then_destroy_leaves_nothing_live);
    RUN_TEST(name_is_copied_not_borrowed);
    RUN_TEST(bad_arguments_allocate_nothing);
    RUN_TEST(every_allocation_failure_is_cleaned_up);
    RUN_TEST(destroy_null_is_a_no_op);
    RUN_TEST(describe_uses_the_callers_buffer);
    return UTEST_REPORT();
}
