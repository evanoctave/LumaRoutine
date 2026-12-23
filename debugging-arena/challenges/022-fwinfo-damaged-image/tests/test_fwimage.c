/* Tests for the FWPK reader. Do not edit: `make test` must pass with this file as it is.
 *
 * The suite only uses the public API in fwimage.h and checks what the header promises:
 * the right status for every kind of damage, `*out == NULL` on error, and no heap block
 * left behind (or released twice) on any path. */
#include <stdio.h>
#include <string.h>

#include "fwimage.h"
#include "mem.h"
#include "mkimage.h"

static int g_failures;

#define CHECK(cond)                                                                     \
    do {                                                                                \
        if (!(cond)) {                                                                  \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                  \
            g_failures++;                                                               \
        }                                                                               \
    } while (0)

#define RUN(test)                                                                       \
    do {                                                                                \
        printf("[ RUN  ] %s\n", #test);                                                 \
        fflush(stdout);                                                                 \
        int before = g_failures;                                                        \
        test();                                                                         \
        printf("[ %s ] %s\n", g_failures == before ? " OK " : "FAIL", #test);           \
        fflush(stdout);                                                                 \
    } while (0)

static const struct mk_segment k_segs[] = {
    { ".vectors", 0x08004000u, 64, 0x11 },
    { ".text",    0x08004040u, 200, 0x42 },
    { ".rodata",  0x08004108u, 48, 0x77 },
    { ".data",    0x08004138u, 24, 0x99 },
};
#define NSEGS (sizeof k_segs / sizeof k_segs[0])

static uint8_t g_buf[2048];
static size_t g_len;

static void fresh_image(void)
{
    g_len = mk_image(g_buf, sizeof g_buf, k_segs, NSEGS);
}

static size_t payload_offset(size_t seg)
{
    size_t off = FW_HEADER_SIZE + NSEGS * FW_ENTRY_SIZE;
    for (size_t i = 0; i < seg; i++) {
        off += k_segs[i].length;
    }
    return off;
}

/* Parse g_buf and insist on a clean rejection with the given status. */
static void expect_rejected(enum fw_status want, size_t want_segment)
{
    size_t baseline = mem_live();
    struct fw_image *img = (struct fw_image *)g_buf;      /* any non-NULL value */
    size_t bad = 1234;
    enum fw_status got = fw_image_parse(g_buf, g_len, &img, &bad);

    CHECK(got == want);
    CHECK(img == NULL);
    CHECK(bad == want_segment);
    CHECK(mem_live() == baseline);
    if (got == FW_OK) {
        fw_image_free(img);
    }
}

static void test_valid_image(void)
{
    size_t baseline = mem_live();
    struct fw_image *img = NULL;
    size_t bad = 1234;

    fresh_image();
    CHECK(g_len == FW_HEADER_SIZE + NSEGS * FW_ENTRY_SIZE + 64 + 200 + 48 + 24);
    CHECK(fw_image_parse(g_buf, g_len, &img, &bad) == FW_OK);
    CHECK(img != NULL);
    CHECK(bad == 1234);
    if (img == NULL) {
        return;
    }
    memset(g_buf, 0xEE, sizeof g_buf);           /* the image must not point into the file */

    CHECK(img->fw_version == 0x00020403u);
    CHECK(img->entry == 0x08004000u);
    CHECK(img->segment_count == NSEGS);
    CHECK(fw_image_payload_bytes(img) == 64 + 200 + 48 + 24);
    for (size_t i = 0; i < NSEGS && i < img->segment_count; i++) {
        const struct fw_segment *seg = &img->segments[i];
        CHECK(strcmp(seg->name, k_segs[i].name) == 0);
        CHECK(seg->load_addr == k_segs[i].load_addr);
        CHECK(seg->length == k_segs[i].length);
        int same = 1;
        for (uint32_t k = 0; k < seg->length; k++) {
            same &= (seg->data[k] == mk_payload_byte(k_segs[i].seed, k));
        }
        CHECK(same);
    }
    CHECK(fw_image_find(img, 0x08004000u) == &img->segments[0]);
    CHECK(fw_image_find(img, 0x08004107u) == &img->segments[1]);
    CHECK(fw_image_find(img, 0x08004108u) == &img->segments[2]);
    CHECK(fw_image_find(img, 0x0800414Fu) == &img->segments[3]);
    CHECK(fw_image_find(img, 0x08004150u) == NULL);
    CHECK(fw_image_find(img, 0x08003FFFu) == NULL);
    CHECK(mem_live() == baseline + 2 + NSEGS);

    fw_image_free(img);
    CHECK(mem_live() == baseline);
    fw_image_free(NULL);
}

static void test_header_damage(void)
{
    fresh_image();
    g_len = 10;
    expect_rejected(FW_ERR_TRUNCATED, 1234);

    fresh_image();
    g_buf[0] = 'X';
    expect_rejected(FW_ERR_MAGIC, 1234);

    fresh_image();
    mk_wr16(g_buf + 4, 2);
    mk_seal_header(g_buf);
    expect_rejected(FW_ERR_VERSION, 1234);

    fresh_image();
    g_buf[9] ^= 0x01;                            /* firmware version field, CRC not updated */
    expect_rejected(FW_ERR_HEADER_CRC, 1234);

    fresh_image();
    g_buf[FW_HEADER_SIZE + FW_ENTRY_SIZE + 9] ^= 0x80;    /* a load address in the table */
    expect_rejected(FW_ERR_HEADER_CRC, 1234);

    fresh_image();
    mk_wr16(g_buf + 6, 0);
    mk_seal_header(g_buf);
    expect_rejected(FW_ERR_LAYOUT, 1234);

    fresh_image();
    mk_wr16(g_buf + 6, FW_MAX_SEGMENTS + 1);
    expect_rejected(FW_ERR_LAYOUT, 1234);
}

static void test_truncated_at_every_length(void)
{
    fresh_image();
    size_t full = g_len;
    for (size_t len = 0; len < full; len++) {
        size_t baseline = mem_live();
        struct fw_image *img = NULL;
        g_len = len;
        enum fw_status st = fw_image_parse(g_buf, g_len, &img, NULL);
        if (st != FW_ERR_TRUNCATED || img != NULL || mem_live() != baseline) {
            printf("    length %zu: status %d\n", len, (int)st);
            CHECK(st == FW_ERR_TRUNCATED);
            CHECK(img == NULL);
            CHECK(mem_live() == baseline);
            return;
        }
    }
}

static void test_bad_layout(void)
{
    /* segment 2 points past the end of the file */
    fresh_image();
    mk_wr32(g_buf + FW_HEADER_SIZE + 2 * FW_ENTRY_SIZE + 12, (uint32_t)g_len - 10);
    mk_seal_header(g_buf);
    expect_rejected(FW_ERR_LAYOUT, 2);

    /* segment 0 has length zero */
    fresh_image();
    mk_wr32(g_buf + FW_HEADER_SIZE + 16, 0);
    mk_seal_header(g_buf);
    expect_rejected(FW_ERR_LAYOUT, 0);

    /* last segment wraps the address space */
    fresh_image();
    mk_wr32(g_buf + FW_HEADER_SIZE + 3 * FW_ENTRY_SIZE + 8, 0xFFFFFFF0u);
    mk_seal_header(g_buf);
    expect_rejected(FW_ERR_LAYOUT, 3);
}

static void test_overlapping_segments(void)
{
    fresh_image();
    mk_wr32(g_buf + FW_HEADER_SIZE + 2 * FW_ENTRY_SIZE + 8, 0x08004100u);   /* into .text */
    mk_seal_header(g_buf);
    expect_rejected(FW_ERR_OVERLAP, 2);
}

static void test_payload_damage_first_segment(void)
{
    fresh_image();
    g_buf[payload_offset(0) + 3] ^= 0x10;
    expect_rejected(FW_ERR_SEGMENT_CRC, 0);
}

static void test_payload_damage_middle_segment(void)
{
    fresh_image();
    g_buf[payload_offset(1) + 100] ^= 0x04;
    expect_rejected(FW_ERR_SEGMENT_CRC, 1);
}

static void test_payload_damage_last_segment(void)
{
    fresh_image();
    g_buf[g_len - 1] ^= 0x80;
    expect_rejected(FW_ERR_SEGMENT_CRC, NSEGS - 1);
}

static void test_wrong_crc_in_table(void)
{
    /* The payload is intact but the table carries another CRC (stale build artefact). */
    fresh_image();
    mk_wr32(g_buf + FW_HEADER_SIZE + 1 * FW_ENTRY_SIZE + 20, 0xDEADBEEFu);
    mk_seal_header(g_buf);
    expect_rejected(FW_ERR_SEGMENT_CRC, 1);
}

static void test_good_image_after_bad_ones(void)
{
    /* What the station does all day: reject a damaged download, accept the retry. */
    for (int round = 0; round < 5; round++) {
        size_t baseline = mem_live();
        struct fw_image *img = NULL;

        fresh_image();
        g_buf[payload_offset((size_t)round % NSEGS)] ^= 0x01;
        CHECK(fw_image_parse(g_buf, g_len, &img, NULL) == FW_ERR_SEGMENT_CRC);
        CHECK(img == NULL);

        fresh_image();
        CHECK(fw_image_parse(g_buf, g_len, &img, NULL) == FW_OK);
        CHECK(img != NULL && img->segment_count == NSEGS);
        fw_image_free(img);
        CHECK(mem_live() == baseline);
    }
}

static void test_single_bit_errors_everywhere(void)
{
    /* Invert one bit in every byte of the file in turn. Every byte is covered by a CRC or
     * is a CRC, so each damaged file must be rejected - cleanly. */
    fresh_image();
    size_t full = g_len;
    for (size_t pos = 0; pos < full; pos++) {
        size_t baseline = mem_live();
        struct fw_image *img = NULL;

        fresh_image();
        g_buf[pos] ^= (uint8_t)(1u << (pos % 8));
        enum fw_status st = fw_image_parse(g_buf, g_len, &img, NULL);
        if (st == FW_OK || img != NULL || mem_live() != baseline) {
            printf("    bit error at byte %zu: status %d\n", pos, (int)st);
            CHECK(st != FW_OK);
            CHECK(img == NULL);
            CHECK(mem_live() == baseline);
            fw_image_free(img);
            return;
        }
    }
}

int main(void)
{
    CHECK(crc32_update(0, "123456789", 9) == 0xCBF43926u);

    RUN(test_valid_image);
    RUN(test_header_damage);
    RUN(test_truncated_at_every_length);
    RUN(test_bad_layout);
    RUN(test_overlapping_segments);
    RUN(test_payload_damage_first_segment);
    RUN(test_payload_damage_middle_segment);
    RUN(test_payload_damage_last_segment);
    RUN(test_wrong_crc_in_table);
    RUN(test_good_image_after_bad_ones);
    RUN(test_single_bit_errors_everywhere);

    if (g_failures != 0) {
        printf("\n%d check(s) failed\n", g_failures);
        return 1;
    }
    printf("\nall tests passed\n");
    return 0;
}
