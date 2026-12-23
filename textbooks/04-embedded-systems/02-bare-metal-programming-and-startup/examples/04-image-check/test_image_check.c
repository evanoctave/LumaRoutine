/* test_image_check.c - unit tests for the reset model and the image checks. */
#include "utest.h"
#include "image_check.h"

static const img_layout_t k_f446 = { 0x08000000u, 512u * 1024u, 0x20000000u, 128u * 1024u };

static void put_le32(uint8_t *image, size_t offset, uint32_t v)
{
    image[offset]      = (uint8_t)(v & 0xFFu);
    image[offset + 1u] = (uint8_t)((v >> 8) & 0xFFu);
    image[offset + 2u] = (uint8_t)((v >> 16) & 0xFFu);
    image[offset + 3u] = (uint8_t)((v >> 24) & 0xFFu);
}

/* A 128-byte image: 16 vectors followed by 64 bytes standing in for code. Every handler points
 * at 0x08000040 (the first byte after the table) with the Thumb bit set. */
static void make_good_image(uint8_t image[128])
{
    memset(image, 0, 128u);
    put_le32(image, 0u, 0x20020000u);
    for (size_t i = 1u; i < 16u; i++) {
        put_le32(image, i * 4u, 0x08000041u);
    }
    for (size_t i = 7u; i <= 10u; i++) {
        put_le32(image, i * 4u, 0u);        /* reserved entries */
    }
    put_le32(image, 13u * 4u, 0u);
}

TEST(read_le32_is_little_endian_and_alignment_free)
{
    const uint8_t bytes[] = { 0xAAu, 0x78u, 0x56u, 0x34u, 0x12u };
    EXPECT_EQ_UINT(0x12345678u, img_read_le32(bytes, 1u));   /* odd offset on purpose */
}

TEST(reset_model_splits_word1_into_pc_and_thumb_bit)
{
    uint8_t image[128];
    img_reset_state_t st;
    make_good_image(image);
    ASSERT_EQ_INT(IMG_OK, img_reset_model(image, sizeof image, &st));
    EXPECT_EQ_UINT(0x20020000u, st.msp);
    EXPECT_EQ_UINT(0x08000040u, st.pc);
    EXPECT_TRUE(st.thumb);
}

TEST(reset_model_forces_sp_to_a_multiple_of_four)
{
    uint8_t image[128];
    img_reset_state_t st;
    make_good_image(image);
    put_le32(image, 0u, 0x2001FFFFu);
    ASSERT_EQ_INT(IMG_OK, img_reset_model(image, sizeof image, &st));
    EXPECT_EQ_UINT(0x2001FFFCu, st.msp);
}

TEST(reset_model_needs_eight_bytes)
{
    uint8_t image[128];
    img_reset_state_t st = { 1u, 2u, true };
    make_good_image(image);
    EXPECT_EQ_INT(IMG_TOO_SHORT, img_reset_model(image, 7u, &st));
    EXPECT_EQ_UINT(1u, st.msp);              /* untouched on failure */
}

TEST(good_image_passes_and_counts_handlers)
{
    uint8_t image[128];
    img_report_t rep;
    make_good_image(image);
    EXPECT_EQ_INT(IMG_OK, img_validate(image, sizeof image, &k_f446, IMG_SYSTEM_VECTORS, &rep));
    EXPECT_EQ_UINT(9u, rep.handlers);       /* entries 2-6, 11, 12, 14, 15 */
}

TEST(stack_pointer_must_be_in_ram_top_inclusive)
{
    uint8_t image[128];
    img_report_t rep;
    make_good_image(image);
    put_le32(image, 0u, 0x20020008u);       /* 8 bytes past the end of RAM */
    EXPECT_EQ_INT(IMG_SP_OUTSIDE_RAM, img_validate(image, sizeof image, &k_f446, 16u, &rep));
    put_le32(image, 0u, 0x20000000u);       /* first byte of RAM: nothing can be pushed */
    EXPECT_EQ_INT(IMG_SP_OUTSIDE_RAM, img_validate(image, sizeof image, &k_f446, 16u, &rep));
    put_le32(image, 0u, 0x08000100u);       /* a flash address: the classic swapped-entries bug */
    EXPECT_EQ_INT(IMG_SP_OUTSIDE_RAM, img_validate(image, sizeof image, &k_f446, 16u, &rep));
    put_le32(image, 0u, 0x2001FFFCu);       /* in RAM but only 4-byte aligned */
    EXPECT_EQ_INT(IMG_SP_MISALIGNED, img_validate(image, sizeof image, &k_f446, 16u, &rep));
}

TEST(reset_vector_without_thumb_bit_is_rejected)
{
    uint8_t image[128];
    img_report_t rep;
    make_good_image(image);
    put_le32(image, 4u, 0x08000040u);
    EXPECT_EQ_INT(IMG_RESET_NOT_THUMB, img_validate(image, sizeof image, &k_f446, 16u, &rep));
    EXPECT_FALSE(rep.reset.thumb);
}

TEST(reset_vector_must_point_into_the_image)
{
    uint8_t image[128];
    img_report_t rep;
    make_good_image(image);
    put_le32(image, 4u, 0x08000081u);       /* one byte past the last image byte */
    EXPECT_EQ_INT(IMG_RESET_OUTSIDE_IMAGE, img_validate(image, sizeof image, &k_f446, 16u, &rep));
    put_le32(image, 4u, 0x00000041u);       /* linked for address 0, flashed at 0x08000000 */
    EXPECT_EQ_INT(IMG_RESET_OUTSIDE_IMAGE, img_validate(image, sizeof image, &k_f446, 16u, &rep));
}

TEST(bad_exception_vector_is_reported_with_its_index)
{
    uint8_t image[128];
    img_report_t rep;
    make_good_image(image);
    put_le32(image, 15u * 4u, 0x08000040u); /* SysTick without the Thumb bit */
    EXPECT_EQ_INT(IMG_VECTOR_NOT_THUMB, img_validate(image, sizeof image, &k_f446, 16u, &rep));
    EXPECT_EQ_UINT(15u, rep.bad_vector);
    make_good_image(image);
    put_le32(image, 3u * 4u, 0x20000001u);  /* HardFault handler "in RAM" */
    EXPECT_EQ_INT(IMG_VECTOR_OUTSIDE_IMAGE, img_validate(image, sizeof image, &k_f446, 16u, &rep));
    EXPECT_EQ_UINT(3u, rep.bad_vector);
}

TEST(image_larger_than_flash_is_rejected)
{
    uint8_t image[128];
    img_report_t rep;
    const img_layout_t tiny = { 0x08000000u, 64u, 0x20000000u, 128u * 1024u };
    make_good_image(image);
    EXPECT_EQ_INT(IMG_TOO_BIG, img_validate(image, sizeof image, &tiny, 16u, &rep));
}

TEST(vectors_beyond_the_end_of_a_short_image_are_ignored)
{
    uint8_t image[128];
    img_report_t rep;
    const img_layout_t at0 = { 0x00000000u, 256u * 1024u, 0x20000000u, 64u * 1024u };
    memset(image, 0, sizeof image);
    put_le32(image, 0u, 0x20010000u);
    put_le32(image, 4u, 0x00000009u);       /* code right after the two-entry table */
    EXPECT_EQ_INT(IMG_OK, img_validate(image, 12u, &at0, 16u, &rep));
    EXPECT_EQ_UINT(0u, rep.handlers);
}

TEST(every_status_has_text)
{
    for (int s = (int)IMG_OK; s <= (int)IMG_VECTOR_OUTSIDE_IMAGE; s++) {
        const char *text = img_status_text((img_status_t)s);
        ASSERT_TRUE(text != NULL);
        EXPECT_TRUE(text[0] != '\0');
    }
}

int main(void)
{
    RUN_TEST(read_le32_is_little_endian_and_alignment_free);
    RUN_TEST(reset_model_splits_word1_into_pc_and_thumb_bit);
    RUN_TEST(reset_model_forces_sp_to_a_multiple_of_four);
    RUN_TEST(reset_model_needs_eight_bytes);
    RUN_TEST(good_image_passes_and_counts_handlers);
    RUN_TEST(stack_pointer_must_be_in_ram_top_inclusive);
    RUN_TEST(reset_vector_without_thumb_bit_is_rejected);
    RUN_TEST(reset_vector_must_point_into_the_image);
    RUN_TEST(bad_exception_vector_is_reported_with_its_index);
    RUN_TEST(image_larger_than_flash_is_rejected);
    RUN_TEST(vectors_beyond_the_end_of_a_short_image_are_ignored);
    RUN_TEST(every_status_has_text);
    return UTEST_REPORT();
}
