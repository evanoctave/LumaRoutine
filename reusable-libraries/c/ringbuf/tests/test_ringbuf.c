/*
 * Single-threaded unit tests for eos_ringbuf. The same file is built twice by CMakeLists.txt:
 * once with plain (volatile) indices and once with EOS_RINGBUF_ATOMIC=1. The two-thread stress
 * test lives in test_ringbuf_spsc.c.
 *
 * A few tests assign to rb.head / rb.tail directly. That is deliberate white-box access: it is
 * the only practical way to start a test with the free-running indices a few bytes away from
 * SIZE_MAX and prove that the arithmetic survives their overflow.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eos/compiler.h"
#include "eos/ringbuf.h"
#include "utest.h"

/* ---- helpers ------------------------------------------------------------------------------ */

/* Fill dst with the byte sequence first, first+1, ... (mod 256). */
static void fill_sequence(uint8_t *dst, size_t len, unsigned first)
{
    for (size_t i = 0; i < len; i++) {
        dst[i] = (uint8_t)((first + i) & 0xFFu);
    }
}

/* Move both indices to `start` on an empty buffer (white-box, see the file comment). */
static void set_indices(eos_ringbuf_t *rb, size_t start)
{
    rb->head = start;
    rb->tail = start;
}

/* ---- init --------------------------------------------------------------------------------- */

TEST(init_rejects_bad_arguments)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_init(NULL, storage, sizeof storage));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_init(&rb, NULL, sizeof storage));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_init(&rb, storage, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_init(&rb, storage, 3u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_init(&rb, storage, 6u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_init(&rb, storage, 7u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_init(&rb, storage, SIZE_MAX));
}

TEST(init_accepts_every_power_of_two)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];

    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, 1u));
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, 2u));
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, 4u));
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, 8u));
}

TEST(starts_empty)
{
    eos_ringbuf_t rb;
    uint8_t storage[16];

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    EXPECT_EQ_UINT(0u, eos_ringbuf_used(&rb));
    EXPECT_EQ_UINT(16u, eos_ringbuf_free(&rb));
    EXPECT_EQ_UINT(16u, eos_ringbuf_capacity(&rb));
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
    EXPECT_FALSE(eos_ringbuf_is_full(&rb));
}

/*
 * The largest capacity is the largest power of two a size_t can hold, 2^(N-1). Nothing here
 * touches the (far too small) storage; the test only proves the index arithmetic still tells
 * "empty" and "full" apart at that size.
 */
TEST(largest_capacity_keeps_empty_and_full_distinct)
{
    eos_ringbuf_t rb;
    uint8_t storage[1];
    const size_t largest = (SIZE_MAX >> 1) + 1u;

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, largest));
    EXPECT_EQ_UINT(largest, eos_ringbuf_capacity(&rb));
    EXPECT_EQ_UINT(largest, eos_ringbuf_free(&rb));
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));

    rb.head = largest; /* white-box: pretend `largest` bytes were written */
    EXPECT_EQ_UINT(largest, eos_ringbuf_used(&rb));
    EXPECT_EQ_UINT(0u, eos_ringbuf_free(&rb));
    EXPECT_TRUE(eos_ringbuf_is_full(&rb));
    EXPECT_FALSE(eos_ringbuf_is_empty(&rb));
}

/* ---- NULL and uninitialised control blocks ------------------------------------------------ */

static void expect_every_call_refuses(eos_ringbuf_t *rb)
{
    uint8_t byte = 0xA5u;
    uint8_t buf[4] = {1u, 2u, 3u, 4u};
    uint8_t marker = 0u;
    const uint8_t *rptr = &marker;
    uint8_t *wptr = &marker;

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_reset(rb));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_set_overwrite(rb, true));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_put(rb, 1u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_get(rb, &byte));
    EXPECT_EQ_UINT(0xA5u, byte);
    EXPECT_EQ_UINT(0u, eos_ringbuf_write(rb, buf, sizeof buf));
    EXPECT_EQ_UINT(0u, eos_ringbuf_read(rb, buf, sizeof buf));
    EXPECT_EQ_UINT(0u, eos_ringbuf_peek(rb, 0u, buf, sizeof buf));
    EXPECT_EQ_UINT(0u, eos_ringbuf_skip(rb, 1u));
    EXPECT_EQ_UINT(0u, eos_ringbuf_read_region(rb, &rptr));
    EXPECT_NULL(rptr);
    EXPECT_EQ_UINT(0u, eos_ringbuf_write_region(rb, &wptr));
    EXPECT_NULL(wptr);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_read_commit(rb, 0u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_write_commit(rb, 0u));
    EXPECT_EQ_UINT(0u, eos_ringbuf_used(rb));
    EXPECT_EQ_UINT(0u, eos_ringbuf_free(rb));
    EXPECT_EQ_UINT(0u, eos_ringbuf_capacity(rb));
    EXPECT_TRUE(eos_ringbuf_is_empty(rb));
    EXPECT_TRUE(eos_ringbuf_is_full(rb));
}

TEST(null_control_block_is_refused_everywhere)
{
    expect_every_call_refuses(NULL);
}

/* Static storage is zero-filled: this is what an interrupt sees if it fires before init. */
static eos_ringbuf_t never_initialised;

TEST(zero_filled_control_block_is_refused_everywhere)
{
    expect_every_call_refuses(&never_initialised);
}

TEST(null_data_pointers_are_refused)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t buf[4] = {1u, 2u, 3u, 4u};

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_UINT(4u, eos_ringbuf_write(&rb, buf, sizeof buf));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_ringbuf_get(&rb, NULL));
    EXPECT_EQ_UINT(0u, eos_ringbuf_write(&rb, NULL, 4u));
    EXPECT_EQ_UINT(0u, eos_ringbuf_read(&rb, NULL, 4u));
    EXPECT_EQ_UINT(0u, eos_ringbuf_peek(&rb, 0u, NULL, 4u));
    EXPECT_EQ_UINT(0u, eos_ringbuf_read_region(&rb, NULL));
    EXPECT_EQ_UINT(0u, eos_ringbuf_write_region(&rb, NULL));
    EXPECT_EQ_UINT(4u, eos_ringbuf_used(&rb)); /* none of the refused calls changed anything */
}

/* ---- put / get ---------------------------------------------------------------------------- */

TEST(put_get_is_fifo_and_uses_every_byte)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t byte = 0u;

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    for (unsigned i = 0; i < 8u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, (uint8_t)(10u + i)));
        EXPECT_EQ_UINT(i + 1u, eos_ringbuf_used(&rb));
    }
    EXPECT_TRUE(eos_ringbuf_is_full(&rb)); /* all 8 bytes of an 8-byte array are in use */
    EXPECT_EQ_UINT(0u, eos_ringbuf_free(&rb));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_ringbuf_put(&rb, 99u));
    EXPECT_EQ_UINT(8u, eos_ringbuf_used(&rb));

    for (unsigned i = 0; i < 8u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_ringbuf_get(&rb, &byte));
        EXPECT_EQ_UINT(10u + i, byte);
    }
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
    byte = 0x5Au;
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_ringbuf_get(&rb, &byte));
    EXPECT_EQ_UINT(0x5Au, byte); /* untouched on error */
}

TEST(capacity_one_works)
{
    eos_ringbuf_t rb;
    uint8_t storage[1];
    uint8_t byte = 0u;

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, 1u));
    EXPECT_EQ_UINT(1u, eos_ringbuf_capacity(&rb));
    for (unsigned i = 0; i < 5u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, (uint8_t)i));
        EXPECT_TRUE(eos_ringbuf_is_full(&rb));
        EXPECT_EQ_INT(EOS_ERR_FULL, eos_ringbuf_put(&rb, 0xEEu));
        EXPECT_EQ_INT(EOS_OK, eos_ringbuf_get(&rb, &byte));
        EXPECT_EQ_UINT(i, byte);
        EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
    }
}

TEST(put_get_wraps_around_the_storage_many_times)
{
    eos_ringbuf_t rb;
    uint8_t storage[4];
    uint8_t byte = 0u;

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    /* Keep 3 bytes in flight so the read and write positions cross the end again and again. */
    for (unsigned i = 0; i < 3u; i++) {
        ASSERT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, (uint8_t)i));
    }
    for (unsigned i = 3u; i < 1000u; i++) {
        ASSERT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, (uint8_t)(i & 0xFFu)));
        ASSERT_EQ_INT(EOS_OK, eos_ringbuf_get(&rb, &byte));
        ASSERT_EQ_UINT((i - 3u) & 0xFFu, byte);
    }
    EXPECT_EQ_UINT(3u, eos_ringbuf_used(&rb));
}

/* ---- bulk write / read -------------------------------------------------------------------- */

TEST(write_and_read_round_trip)
{
    eos_ringbuf_t rb;
    uint8_t storage[16];
    uint8_t in[10];
    uint8_t out[10];

    fill_sequence(in, sizeof in, 100u);
    memset(out, 0, sizeof out);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));

    EXPECT_EQ_UINT(10u, eos_ringbuf_write(&rb, in, sizeof in));
    EXPECT_EQ_UINT(10u, eos_ringbuf_used(&rb));
    EXPECT_EQ_UINT(6u, eos_ringbuf_free(&rb));
    EXPECT_EQ_UINT(10u, eos_ringbuf_read(&rb, out, sizeof out));
    EXPECT_EQ_MEM(in, out, sizeof in);
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
}

TEST(write_is_truncated_when_space_runs_out)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t in[12];
    uint8_t out[12];

    fill_sequence(in, sizeof in, 1u);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));

    EXPECT_EQ_UINT(5u, eos_ringbuf_write(&rb, in, 5u));
    EXPECT_EQ_UINT(3u, eos_ringbuf_write(&rb, in + 5, 7u)); /* only 3 of 7 fit */
    EXPECT_TRUE(eos_ringbuf_is_full(&rb));
    EXPECT_EQ_UINT(0u, eos_ringbuf_write(&rb, in, 1u));     /* full: nothing accepted */

    EXPECT_EQ_UINT(8u, eos_ringbuf_read(&rb, out, sizeof out)); /* asks for 12, gets 8 */
    EXPECT_EQ_MEM(in, out, 8u);
    EXPECT_EQ_UINT(0u, eos_ringbuf_read(&rb, out, sizeof out)); /* empty */
}

TEST(zero_length_transfers_do_nothing)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t buf[2] = {7u, 8u};

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, 42u));

    EXPECT_EQ_UINT(0u, eos_ringbuf_write(&rb, buf, 0u));
    EXPECT_EQ_UINT(0u, eos_ringbuf_read(&rb, buf, 0u));
    EXPECT_EQ_UINT(0u, eos_ringbuf_peek(&rb, 0u, buf, 0u));
    EXPECT_EQ_UINT(0u, eos_ringbuf_skip(&rb, 0u));
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_read_commit(&rb, 0u));
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_write_commit(&rb, 0u));
    EXPECT_EQ_UINT(1u, eos_ringbuf_used(&rb));
    EXPECT_EQ_UINT(7u, buf[0]);
}

TEST(bulk_transfers_split_across_the_end_of_storage)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t in[6];
    uint8_t out[6];

    fill_sequence(in, sizeof in, 50u);
    memset(out, 0, sizeof out);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));

    /* Advance both positions to 5, so a 6-byte write occupies slots 5,6,7,0,1,2. */
    ASSERT_EQ_UINT(5u, eos_ringbuf_write(&rb, in, 5u));
    ASSERT_EQ_UINT(5u, eos_ringbuf_skip(&rb, 5u));

    EXPECT_EQ_UINT(6u, eos_ringbuf_write(&rb, in, sizeof in));
    EXPECT_EQ_UINT(50u, storage[5]); /* first part at the end ... */
    EXPECT_EQ_UINT(52u, storage[7]);
    EXPECT_EQ_UINT(53u, storage[0]); /* ... second part at the start */
    EXPECT_EQ_UINT(55u, storage[2]);

    EXPECT_EQ_UINT(6u, eos_ringbuf_read(&rb, out, sizeof out));
    EXPECT_EQ_MEM(in, out, sizeof in);
}

TEST(huge_length_arguments_are_clamped)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t in[8];
    uint8_t out[8];

    fill_sequence(in, sizeof in, 1u);
    memset(out, 0, sizeof out);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));

    /* SIZE_MAX says "as much as possible"; the functions touch only what really fits. */
    EXPECT_EQ_UINT(8u, eos_ringbuf_write(&rb, in, SIZE_MAX));
    EXPECT_EQ_UINT(0u, eos_ringbuf_peek(&rb, SIZE_MAX, out, SIZE_MAX));
    EXPECT_EQ_UINT(1u, eos_ringbuf_peek(&rb, 7u, out, SIZE_MAX));
    EXPECT_EQ_UINT(8u, out[0]);
    EXPECT_EQ_UINT(8u, eos_ringbuf_read(&rb, out, SIZE_MAX));
    EXPECT_EQ_MEM(in, out, sizeof in);

    ASSERT_EQ_UINT(3u, eos_ringbuf_write(&rb, in, 3u));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_ringbuf_read_commit(&rb, SIZE_MAX));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_ringbuf_write_commit(&rb, SIZE_MAX));
    EXPECT_EQ_UINT(3u, eos_ringbuf_skip(&rb, SIZE_MAX)); /* consumer-side flush */
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
}

/* ---- peek / skip / reset ------------------------------------------------------------------ */

TEST(peek_copies_without_consuming)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t in[6];
    uint8_t out[6];

    fill_sequence(in, sizeof in, 20u);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_UINT(6u, eos_ringbuf_write(&rb, in, sizeof in));

    memset(out, 0, sizeof out);
    EXPECT_EQ_UINT(6u, eos_ringbuf_peek(&rb, 0u, out, sizeof out));
    EXPECT_EQ_MEM(in, out, 6u);
    EXPECT_EQ_UINT(6u, eos_ringbuf_used(&rb)); /* still there */

    memset(out, 0, sizeof out);
    EXPECT_EQ_UINT(2u, eos_ringbuf_peek(&rb, 2u, out, 2u)); /* a window in the middle */
    EXPECT_EQ_UINT(22u, out[0]);
    EXPECT_EQ_UINT(23u, out[1]);

    EXPECT_EQ_UINT(1u, eos_ringbuf_peek(&rb, 5u, out, 6u)); /* runs out after one byte */
    EXPECT_EQ_UINT(25u, out[0]);
    EXPECT_EQ_UINT(0u, eos_ringbuf_peek(&rb, 6u, out, 6u)); /* offset == used */
    EXPECT_EQ_UINT(0u, eos_ringbuf_peek(&rb, 7u, out, 6u)); /* offset beyond used */
}

TEST(peek_follows_data_across_the_end_of_storage)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t in[7];
    uint8_t out[7];

    fill_sequence(in, sizeof in, 70u);
    memset(out, 0, sizeof out);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_UINT(6u, eos_ringbuf_write(&rb, in, 6u));
    ASSERT_EQ_UINT(6u, eos_ringbuf_skip(&rb, 6u));
    ASSERT_EQ_UINT(7u, eos_ringbuf_write(&rb, in, sizeof in)); /* slots 6,7,0,1,2,3,4 */

    EXPECT_EQ_UINT(4u, eos_ringbuf_peek(&rb, 1u, out, 4u)); /* slots 7,0,1,2 */
    EXPECT_EQ_MEM(in + 1, out, 4u);
}

TEST(skip_discards_and_clamps)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t in[5];
    uint8_t byte = 0u;

    fill_sequence(in, sizeof in, 1u);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_UINT(5u, eos_ringbuf_write(&rb, in, sizeof in));

    EXPECT_EQ_UINT(2u, eos_ringbuf_skip(&rb, 2u));
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_get(&rb, &byte));
    EXPECT_EQ_UINT(3u, byte);
    EXPECT_EQ_UINT(2u, eos_ringbuf_skip(&rb, 100u)); /* only 2 left */
    EXPECT_EQ_UINT(0u, eos_ringbuf_skip(&rb, 1u));
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
}

TEST(reset_empties_and_keeps_the_mode)
{
    eos_ringbuf_t rb;
    uint8_t storage[4];
    uint8_t in[4] = {1u, 2u, 3u, 4u};
    uint8_t byte = 0u;
    uint8_t *region = NULL;

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_set_overwrite(&rb, true));
    ASSERT_EQ_UINT(3u, eos_ringbuf_write(&rb, in, 3u));

    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_reset(&rb));
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
    EXPECT_EQ_UINT(4u, eos_ringbuf_free(&rb));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_ringbuf_get(&rb, &byte));
    /* Both indices are back at zero, so the whole array is one contiguous region again. */
    EXPECT_EQ_UINT(4u, eos_ringbuf_write_region(&rb, &region));
    EXPECT_EQ_PTR(storage, region);

    /* Overwrite mode survived the reset: a fifth put is accepted. */
    ASSERT_EQ_UINT(4u, eos_ringbuf_write(&rb, in, sizeof in));
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, 5u));
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_get(&rb, &byte));
    EXPECT_EQ_UINT(2u, byte);
}

/* ---- zero-copy access --------------------------------------------------------------------- */

TEST(write_region_then_commit)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t *region = NULL;
    uint8_t out[8];

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));

    EXPECT_EQ_UINT(8u, eos_ringbuf_write_region(&rb, &region)); /* empty: whole array */
    EXPECT_EQ_PTR(storage, region);
    fill_sequence(region, 5u, 30u);
    EXPECT_EQ_UINT(0u, eos_ringbuf_used(&rb)); /* nothing visible before the commit */
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_write_commit(&rb, 5u));
    EXPECT_EQ_UINT(5u, eos_ringbuf_used(&rb));

    EXPECT_EQ_UINT(3u, eos_ringbuf_write_region(&rb, &region)); /* the rest, up to the end */
    EXPECT_EQ_PTR(storage + 5, region);
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_ringbuf_write_commit(&rb, 4u)); /* more than is free */
    EXPECT_EQ_UINT(5u, eos_ringbuf_used(&rb));

    EXPECT_EQ_UINT(5u, eos_ringbuf_read(&rb, out, sizeof out));
    EXPECT_EQ_UINT(30u, out[0]);
    EXPECT_EQ_UINT(34u, out[4]);
}

TEST(write_region_is_limited_by_wrap_and_by_unread_data)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t *region = NULL;
    uint8_t in[8];

    fill_sequence(in, sizeof in, 1u);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_UINT(6u, eos_ringbuf_write(&rb, in, 6u));
    ASSERT_EQ_UINT(4u, eos_ringbuf_skip(&rb, 4u)); /* unread: slots 4,5; free: 6,7,0,1,2,3 */

    EXPECT_EQ_UINT(2u, eos_ringbuf_write_region(&rb, &region)); /* 6 free, 2 before the end */
    EXPECT_EQ_PTR(storage + 6, region);
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_write_commit(&rb, 2u));

    EXPECT_EQ_UINT(4u, eos_ringbuf_write_region(&rb, &region)); /* now limited by slot 4 */
    EXPECT_EQ_PTR(storage, region);
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_write_commit(&rb, 4u));

    EXPECT_TRUE(eos_ringbuf_is_full(&rb));
    EXPECT_EQ_UINT(0u, eos_ringbuf_write_region(&rb, &region)); /* full */
    EXPECT_NOT_NULL(region); /* still a valid pointer, just zero bytes long */
}

TEST(read_region_then_commit)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    const uint8_t *region = NULL;
    uint8_t in[7];

    fill_sequence(in, sizeof in, 60u);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));

    EXPECT_EQ_UINT(0u, eos_ringbuf_read_region(&rb, &region)); /* empty */
    EXPECT_NOT_NULL(region);

    ASSERT_EQ_UINT(5u, eos_ringbuf_write(&rb, in, 5u));
    ASSERT_EQ_UINT(5u, eos_ringbuf_skip(&rb, 5u));
    ASSERT_EQ_UINT(7u, eos_ringbuf_write(&rb, in, sizeof in)); /* slots 5,6,7,0,1,2,3 */

    EXPECT_EQ_UINT(3u, eos_ringbuf_read_region(&rb, &region)); /* first part: to the end */
    EXPECT_EQ_PTR(storage + 5, region);
    EXPECT_EQ_MEM(in, region, 3u);
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_ringbuf_read_commit(&rb, 8u)); /* more than is unread */
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_read_commit(&rb, 2u));        /* partial consume */

    EXPECT_EQ_UINT(1u, eos_ringbuf_read_region(&rb, &region));
    EXPECT_EQ_UINT(62u, region[0]);
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_read_commit(&rb, 1u));

    EXPECT_EQ_UINT(4u, eos_ringbuf_read_region(&rb, &region)); /* second part: from the start */
    EXPECT_EQ_PTR(storage, region);
    EXPECT_EQ_MEM(in + 3, region, 4u);
    EXPECT_EQ_INT(EOS_OK, eos_ringbuf_read_commit(&rb, 4u));
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
}

/* ---- overwrite-oldest mode ---------------------------------------------------------------- */

TEST(overwrite_put_drops_the_oldest_byte)
{
    eos_ringbuf_t rb;
    uint8_t storage[4];
    uint8_t out[4];

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_set_overwrite(&rb, true));
    for (unsigned i = 1u; i <= 10u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, (uint8_t)i));
    }
    EXPECT_EQ_UINT(4u, eos_ringbuf_used(&rb));
    EXPECT_EQ_UINT(4u, eos_ringbuf_read(&rb, out, sizeof out));
    EXPECT_EQ_UINT(7u, out[0]); /* the last four of 1..10 */
    EXPECT_EQ_UINT(10u, out[3]);
}

TEST(overwrite_write_drops_just_enough)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t in[6];
    uint8_t out[8];

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_set_overwrite(&rb, true));

    fill_sequence(in, sizeof in, 1u);  /* 1..6 */
    EXPECT_EQ_UINT(6u, eos_ringbuf_write(&rb, in, sizeof in));
    fill_sequence(in, sizeof in, 7u);  /* 7..12: 2 fit, 4 old bytes must go */
    EXPECT_EQ_UINT(6u, eos_ringbuf_write(&rb, in, sizeof in));

    EXPECT_TRUE(eos_ringbuf_is_full(&rb));
    EXPECT_EQ_UINT(8u, eos_ringbuf_read(&rb, out, sizeof out));
    for (unsigned i = 0; i < 8u; i++) {
        EXPECT_EQ_UINT(5u + i, out[i]); /* 5..12 survive */
    }
}

TEST(overwrite_write_longer_than_capacity_keeps_the_tail_end)
{
    eos_ringbuf_t rb;
    uint8_t storage[4];
    uint8_t in[11];
    uint8_t out[4];

    fill_sequence(in, sizeof in, 1u); /* 1..11 */
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_set_overwrite(&rb, true));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, 200u));

    EXPECT_EQ_UINT(11u, eos_ringbuf_write(&rb, in, sizeof in)); /* reports all 11 accepted */
    EXPECT_EQ_UINT(4u, eos_ringbuf_used(&rb));
    EXPECT_EQ_UINT(4u, eos_ringbuf_read(&rb, out, sizeof out));
    EXPECT_EQ_UINT(8u, out[0]);
    EXPECT_EQ_UINT(11u, out[3]);
}

TEST(overwrite_can_be_switched_off_again)
{
    eos_ringbuf_t rb;
    uint8_t storage[2];

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_set_overwrite(&rb, true));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, 1u));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, 2u));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_put(&rb, 3u));

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_set_overwrite(&rb, false));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_ringbuf_put(&rb, 4u));
}

TEST(write_region_never_covers_unread_data_even_in_overwrite_mode)
{
    eos_ringbuf_t rb;
    uint8_t storage[4];
    uint8_t *region = NULL;
    uint8_t in[4] = {1u, 2u, 3u, 4u};

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_set_overwrite(&rb, true));
    ASSERT_EQ_UINT(4u, eos_ringbuf_write(&rb, in, sizeof in));

    EXPECT_EQ_UINT(0u, eos_ringbuf_write_region(&rb, &region));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_ringbuf_write_commit(&rb, 1u));
}

/* ---- overflow of the free-running indices ------------------------------------------------- */

TEST(indices_survive_size_t_overflow)
{
    eos_ringbuf_t rb;
    uint8_t storage[8];
    uint8_t in[8];
    uint8_t out[8];
    const uint8_t *region = NULL;

    fill_sequence(in, sizeof in, 90u);
    memset(out, 0, sizeof out);
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, sizeof storage));
    set_indices(&rb, SIZE_MAX - 2u); /* three more bytes and head overflows to 0 */

    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
    EXPECT_EQ_UINT(8u, eos_ringbuf_free(&rb));

    EXPECT_EQ_UINT(8u, eos_ringbuf_write(&rb, in, sizeof in)); /* head is now 5, tail huge */
    EXPECT_EQ_UINT(8u, eos_ringbuf_used(&rb));
    EXPECT_TRUE(eos_ringbuf_is_full(&rb));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_ringbuf_put(&rb, 0u));

    EXPECT_EQ_UINT(8u, eos_ringbuf_peek(&rb, 0u, out, sizeof out));
    EXPECT_EQ_MEM(in, out, sizeof in);
    EXPECT_EQ_UINT(3u, eos_ringbuf_read_region(&rb, &region)); /* SIZE_MAX-2 maps to slot 5 */
    EXPECT_EQ_PTR(storage + 5, region);

    memset(out, 0, sizeof out);
    EXPECT_EQ_UINT(8u, eos_ringbuf_read(&rb, out, sizeof out)); /* tail overflows too */
    EXPECT_EQ_MEM(in, out, sizeof in);
    EXPECT_TRUE(eos_ringbuf_is_empty(&rb));
}

/* ---- randomized comparison against a model ------------------------------------------------ */

/*
 * The model is the dumbest correct FIFO: a flat array with the oldest byte at index 0, shifted
 * with memmove on every removal. It shares no logic with the ring buffer.
 */
#define MODEL_MAX 64u

struct model {
    uint8_t bytes[MODEL_MAX];
    size_t count;
    size_t capacity;
    bool overwrite;
};

static void model_drop(struct model *m, size_t n)
{
    memmove(m->bytes, m->bytes + n, m->count - n);
    m->count -= n;
}

/* Returns the number of bytes the ring buffer is expected to report as accepted. */
static size_t model_write(struct model *m, const uint8_t *data, size_t len)
{
    size_t space = m->capacity - m->count;

    if (!m->overwrite) {
        size_t n = EOS_MIN(len, space);
        memcpy(m->bytes + m->count, data, n);
        m->count += n;
        return n;
    }
    for (size_t i = 0; i < len; i++) { /* one byte at a time: obviously right */
        if (m->count == m->capacity) {
            model_drop(m, 1u);
        }
        m->bytes[m->count++] = data[i];
    }
    return len;
}

/* xorshift32: small, deterministic, good enough to drive a test. */
static uint32_t rng_state;

static uint32_t rng_next(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static size_t rng_below(size_t bound)
{
    return (size_t)(rng_next() % (uint32_t)bound);
}

static void check_same_content(const eos_ringbuf_t *rb, const struct model *m)
{
    uint8_t copy[MODEL_MAX];

    EXPECT_EQ_UINT(m->count, eos_ringbuf_used(rb));
    EXPECT_EQ_UINT(m->capacity - m->count, eos_ringbuf_free(rb));
    EXPECT_TRUE(eos_ringbuf_is_empty(rb) == (m->count == 0u));
    EXPECT_TRUE(eos_ringbuf_is_full(rb) == (m->count == m->capacity));
    EXPECT_EQ_UINT(m->count, eos_ringbuf_peek(rb, 0u, copy, sizeof copy));
    EXPECT_EQ_MEM(m->bytes, copy, m->count);
}

static void random_step(eos_ringbuf_t *rb, struct model *m)
{
    uint8_t data[MODEL_MAX + 8u];
    uint8_t out[MODEL_MAX + 8u];
    size_t len = rng_below(m->capacity + 4u); /* sometimes more than the capacity */
    size_t got;

    for (size_t i = 0; i < len; i++) {
        data[i] = (uint8_t)(rng_next() & 0xFFu);
    }

    switch (rng_below(8u)) {
    case 0u: { /* put */
        eos_status_t expected = (m->count == m->capacity && !m->overwrite) ? EOS_ERR_FULL : EOS_OK;
        EXPECT_EQ_INT(expected, eos_ringbuf_put(rb, data[0]));
        (void)model_write(m, data, 1u);
        break;
    }
    case 1u: { /* get */
        uint8_t byte = 0u;
        if (m->count == 0u) {
            EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_ringbuf_get(rb, &byte));
        } else {
            EXPECT_EQ_INT(EOS_OK, eos_ringbuf_get(rb, &byte));
            EXPECT_EQ_UINT(m->bytes[0], byte);
            model_drop(m, 1u);
        }
        break;
    }
    case 2u: /* write */
        EXPECT_EQ_UINT(model_write(m, data, len), eos_ringbuf_write(rb, data, len));
        break;
    case 3u: /* read */
        got = eos_ringbuf_read(rb, out, len);
        EXPECT_EQ_UINT(EOS_MIN(len, m->count), got);
        EXPECT_EQ_MEM(m->bytes, out, got);
        model_drop(m, got);
        break;
    case 4u: { /* peek at a random offset */
        size_t offset = rng_below(m->capacity + 2u);
        size_t expected = (offset >= m->count) ? 0u : EOS_MIN(len, m->count - offset);
        got = eos_ringbuf_peek(rb, offset, out, len);
        EXPECT_EQ_UINT(expected, got);
        if (got > 0u) {
            EXPECT_EQ_MEM(m->bytes + offset, out, got);
        }
        break;
    }
    case 5u: /* skip */
        got = eos_ringbuf_skip(rb, len);
        EXPECT_EQ_UINT(EOS_MIN(len, m->count), got);
        model_drop(m, got);
        break;
    case 6u: { /* zero-copy write of part of the offered region */
        uint8_t *region = NULL;
        size_t offered = eos_ringbuf_write_region(rb, &region);
        size_t n = EOS_MIN(len, offered);
        EXPECT_TRUE(offered <= m->capacity - m->count);
        EXPECT_TRUE((offered > 0u) || (m->count == m->capacity));
        memcpy(region, data, n);
        EXPECT_EQ_INT(EOS_OK, eos_ringbuf_write_commit(rb, n));
        memcpy(m->bytes + m->count, data, n); /* never overwrites, in either mode */
        m->count += n;
        break;
    }
    default: { /* zero-copy read of part of the offered region */
        const uint8_t *region = NULL;
        size_t offered = eos_ringbuf_read_region(rb, &region);
        size_t n = EOS_MIN(len, offered);
        EXPECT_TRUE(offered <= m->count);
        EXPECT_TRUE((offered > 0u) || (m->count == 0u));
        EXPECT_EQ_MEM(m->bytes, region, offered);
        EXPECT_EQ_INT(EOS_OK, eos_ringbuf_read_commit(rb, n));
        model_drop(m, n);
        break;
    }
    }
}

static void run_random_scenario(size_t capacity, bool overwrite, size_t start_index, uint32_t seed)
{
    eos_ringbuf_t rb;
    uint8_t storage[MODEL_MAX];
    struct model m;

    memset(&m, 0, sizeof m);
    m.capacity = capacity;
    m.overwrite = overwrite;
    rng_state = seed;

    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_init(&rb, storage, capacity));
    ASSERT_EQ_INT(EOS_OK, eos_ringbuf_set_overwrite(&rb, overwrite));
    set_indices(&rb, start_index);

    for (unsigned step = 0; step < 20000u; step++) {
        random_step(&rb, &m);
        check_same_content(&rb, &m);
        if (utest_g.failures != utest_g.failures_before) {
            return; /* one broken step is enough; do not print 20000 follow-on failures */
        }
    }
}

TEST(random_operations_match_the_model)
{
    static const size_t capacities[] = {1u, 2u, 8u, 64u};

    for (size_t i = 0; i < EOS_ARRAY_LEN(capacities); i++) {
        uint32_t seed = 0xC0FFEE01u + (uint32_t)i;
        run_random_scenario(capacities[i], false, 0u, seed);
        run_random_scenario(capacities[i], true, 0u, seed + 100u);
        /* Same again, starting 100 bytes before the indices overflow. */
        run_random_scenario(capacities[i], false, SIZE_MAX - 100u, seed + 200u);
        run_random_scenario(capacities[i], true, SIZE_MAX - 100u, seed + 300u);
    }
}

int main(void)
{
    RUN_TEST(init_rejects_bad_arguments);
    RUN_TEST(init_accepts_every_power_of_two);
    RUN_TEST(starts_empty);
    RUN_TEST(largest_capacity_keeps_empty_and_full_distinct);
    RUN_TEST(null_control_block_is_refused_everywhere);
    RUN_TEST(zero_filled_control_block_is_refused_everywhere);
    RUN_TEST(null_data_pointers_are_refused);
    RUN_TEST(put_get_is_fifo_and_uses_every_byte);
    RUN_TEST(capacity_one_works);
    RUN_TEST(put_get_wraps_around_the_storage_many_times);
    RUN_TEST(write_and_read_round_trip);
    RUN_TEST(write_is_truncated_when_space_runs_out);
    RUN_TEST(zero_length_transfers_do_nothing);
    RUN_TEST(bulk_transfers_split_across_the_end_of_storage);
    RUN_TEST(huge_length_arguments_are_clamped);
    RUN_TEST(peek_copies_without_consuming);
    RUN_TEST(peek_follows_data_across_the_end_of_storage);
    RUN_TEST(skip_discards_and_clamps);
    RUN_TEST(reset_empties_and_keeps_the_mode);
    RUN_TEST(write_region_then_commit);
    RUN_TEST(write_region_is_limited_by_wrap_and_by_unread_data);
    RUN_TEST(read_region_then_commit);
    RUN_TEST(overwrite_put_drops_the_oldest_byte);
    RUN_TEST(overwrite_write_drops_just_enough);
    RUN_TEST(overwrite_write_longer_than_capacity_keeps_the_tail_end);
    RUN_TEST(overwrite_can_be_switched_off_again);
    RUN_TEST(write_region_never_covers_unread_data_even_in_overwrite_mode);
    RUN_TEST(indices_survive_size_t_overflow);
    RUN_TEST(random_operations_match_the_model);
    return UTEST_REPORT();
}
