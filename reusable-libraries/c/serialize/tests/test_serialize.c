/* Tests for eos_serialize: hand-computed vectors, truncation at every byte, random round-trips. */
#include "utest.h"

#include "eos/serialize.h"

static uint64_t rng_state = UINT64_C(0x9E3779B97F4A7C15);
static uint64_t rng(void) /* xorshift64 with a fixed seed */
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

/* Every byte position is exercised, including odd (misaligned) addresses. */
TEST(load_store_byte_order)
{
    static const uint8_t v[9] = {0xEE, 0x81, 0x02, 0x83, 0x04, 0x85, 0x06, 0x87, 0x08};
    const uint8_t *p = v + 1;
    EXPECT_EQ_UINT(0x0281u, eos_serialize_load_le16(p));
    EXPECT_EQ_UINT(0x8102u, eos_serialize_load_be16(p));
    EXPECT_EQ_UINT(0x04830281u, eos_serialize_load_le32(p));
    EXPECT_EQ_UINT(0x81028304u, eos_serialize_load_be32(p));
    EXPECT_EQ_UINT(UINT64_C(0x0887068504830281), eos_serialize_load_le64(p));
    EXPECT_EQ_UINT(UINT64_C(0x8102830485068708), eos_serialize_load_be64(p));

    uint8_t o[9];
    eos_serialize_store_le16(o + 1, 0x0281u);
    EXPECT_EQ_MEM(p, o + 1, 2);
    eos_serialize_store_be16(o + 1, 0x8102u);
    EXPECT_EQ_MEM(p, o + 1, 2);
    eos_serialize_store_le32(o + 1, 0x04830281u);
    EXPECT_EQ_MEM(p, o + 1, 4);
    eos_serialize_store_be32(o + 1, 0x81028304u);
    EXPECT_EQ_MEM(p, o + 1, 4);
    eos_serialize_store_le64(o + 1, UINT64_C(0x0887068504830281));
    EXPECT_EQ_MEM(p, o + 1, 8);
    eos_serialize_store_be64(o + 1, UINT64_C(0x8102830485068708));
    EXPECT_EQ_MEM(p, o + 1, 8);
}

TEST(cursor_vectors_signed_and_float)
{
    static const uint8_t want[] = {
        0xFF,                                           /* i8 -1 */
        0xFE, 0xFF,                                     /* i16 le -2 */
        0x80, 0x00,                                     /* i16 be INT16_MIN */
        0xFD, 0xFF, 0xFF, 0xFF,                         /* i32 le -3 */
        0x80, 0x00, 0x00, 0x00,                         /* i32 be INT32_MIN */
        0xFC, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, /* i64 le -4 */
        0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, /* i64 be INT64_MIN */
        0x00, 0x00, 0xC0, 0x3F,                         /* f32 le 1.5 = 0x3FC00000 */
        0x3F, 0xC0, 0x00, 0x00,                         /* f32 be */
        0, 0, 0, 0, 0, 0, 0x04, 0xC0,                   /* f64 le -2.5 = 0xC004000000000000 */
        0xC0, 0x04, 0, 0, 0, 0, 0, 0,                   /* f64 be */
    };
    uint8_t buf[sizeof want];
    eos_serialize_writer_t w;
    ASSERT_EQ_INT(EOS_OK, eos_serialize_writer_init(&w, buf, sizeof buf));
    eos_serialize_put_i8(&w, -1);
    eos_serialize_put_i16_le(&w, -2);
    eos_serialize_put_i16_be(&w, INT16_MIN);
    eos_serialize_put_i32_le(&w, -3);
    eos_serialize_put_i32_be(&w, INT32_MIN);
    eos_serialize_put_i64_le(&w, -4);
    eos_serialize_put_i64_be(&w, INT64_MIN);
    eos_serialize_put_f32_le(&w, 1.5f);
    eos_serialize_put_f32_be(&w, 1.5f);
    eos_serialize_put_f64_le(&w, -2.5);
    eos_serialize_put_f64_be(&w, -2.5);
    ASSERT_EQ_INT(EOS_OK, eos_serialize_writer_status(&w));
    EXPECT_EQ_UINT(sizeof want, eos_serialize_writer_length(&w));
    EXPECT_EQ_UINT(0, eos_serialize_writer_remaining(&w));
    EXPECT_EQ_MEM(want, buf, sizeof want);

    eos_serialize_reader_t r;
    int8_t a;
    int16_t b, c;
    int32_t d, e;
    int64_t f, g;
    float h, i;
    double j, k;
    ASSERT_EQ_INT(EOS_OK, eos_serialize_reader_init(&r, want, sizeof want));
    eos_serialize_get_i8(&r, &a);
    eos_serialize_get_i16_le(&r, &b);
    eos_serialize_get_i16_be(&r, &c);
    eos_serialize_get_i32_le(&r, &d);
    eos_serialize_get_i32_be(&r, &e);
    eos_serialize_get_i64_le(&r, &f);
    eos_serialize_get_i64_be(&r, &g);
    eos_serialize_get_f32_le(&r, &h);
    eos_serialize_get_f32_be(&r, &i);
    eos_serialize_get_f64_le(&r, &j);
    eos_serialize_get_f64_be(&r, &k);
    ASSERT_EQ_INT(EOS_OK, eos_serialize_reader_status(&r));
    EXPECT_EQ_INT(-1, a);
    EXPECT_EQ_INT(-2, b);
    EXPECT_EQ_INT(INT16_MIN, c);
    EXPECT_EQ_INT(-3, d);
    EXPECT_EQ_INT(INT32_MIN, e);
    EXPECT_EQ_INT(-4, f);
    EXPECT_EQ_INT(INT64_MIN, g);
    EXPECT_NEAR(1.5, h, 0.0);
    EXPECT_NEAR(1.5, i, 0.0);
    EXPECT_NEAR(-2.5, j, 0.0);
    EXPECT_NEAR(-2.5, k, 0.0);
    EXPECT_EQ_UINT(0, eos_serialize_reader_remaining(&r));
}

TEST(float_bit_patterns_survive)
{
    /* A NaN payload and negative zero would be lost by any conversion through arithmetic. */
    const uint32_t patterns[] = {0x7FC12345u, 0x80000000u, 0x00000001u, 0x7F800000u};
    for (size_t n = 0; n < sizeof patterns / sizeof patterns[0]; n++) {
        uint8_t in[4], out[4];
        float f;
        eos_serialize_reader_t r;
        eos_serialize_writer_t w;
        eos_serialize_store_be32(in, patterns[n]);
        eos_serialize_reader_init(&r, in, 4);
        eos_serialize_writer_init(&w, out, 4);
        EXPECT_EQ_INT(EOS_OK, eos_serialize_get_f32_be(&r, &f));
        EXPECT_EQ_INT(EOS_OK, eos_serialize_put_f32_be(&w, f));
        EXPECT_EQ_MEM(in, out, 4);
    }
}

TEST(varint_vectors)
{
    static const struct {
        uint64_t v;
        uint8_t n;
        uint8_t b[10];
    } cases[] = {
        {0, 1, {0x00}},
        {1, 1, {0x01}},
        {127, 1, {0x7F}},
        {128, 2, {0x80, 0x01}},
        {300, 2, {0xAC, 0x02}},
        {16383, 2, {0xFF, 0x7F}},
        {16384, 3, {0x80, 0x80, 0x01}},
        {UINT64_MAX, 10, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01}},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint8_t buf[10];
        uint64_t got;
        eos_serialize_writer_t w;
        eos_serialize_reader_t r;
        eos_serialize_writer_init(&w, buf, sizeof buf);
        EXPECT_EQ_INT(EOS_OK, eos_serialize_put_uvarint(&w, cases[i].v));
        ASSERT_EQ_UINT(cases[i].n, eos_serialize_writer_length(&w));
        EXPECT_EQ_MEM(cases[i].b, buf, cases[i].n);
        eos_serialize_reader_init(&r, buf, cases[i].n);
        EXPECT_EQ_INT(EOS_OK, eos_serialize_get_uvarint(&r, &got));
        EXPECT_EQ_UINT(cases[i].v, got);
        for (size_t cut = 0; cut < cases[i].n; cut++) { /* every truncation */
            eos_serialize_reader_init(&r, buf, cut);
            EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_get_uvarint(&r, &got));
            EXPECT_EQ_UINT(0, got);
            EXPECT_EQ_UINT(0, eos_serialize_reader_pos(&r));
        }
    }
}

TEST(varint_rejects_bad_input)
{
    static const uint8_t too_big[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x02};
    static const uint8_t too_long[] = {0x80, 0x80, 0x80, 0x80, 0x80, 0x80,
                                       0x80, 0x80, 0x80, 0x81, 0x00};
    static const uint8_t padded[] = {0x80, 0x00};
    eos_serialize_reader_t r;
    uint64_t v;
    int64_t s;
    eos_serialize_reader_init(&r, too_big, sizeof too_big);
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_serialize_get_uvarint(&r, &v));
    eos_serialize_reader_init(&r, too_long, sizeof too_long);
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_serialize_get_uvarint(&r, &v));
    eos_serialize_reader_init(&r, padded, sizeof padded);
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_serialize_get_svarint(&r, &s));
    EXPECT_EQ_INT(0, s);
    EXPECT_EQ_UINT(0, eos_serialize_reader_pos(&r));
}

TEST(zigzag)
{
    static const struct {
        int64_t s;
        uint64_t u;
    } cases[] = {{0, 0},  {-1, 1},           {1, 2},
                 {-2, 3}, {2147483647, 4294967294u}, {INT64_MAX, UINT64_MAX - 1},
                 {INT64_MIN, UINT64_MAX}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        EXPECT_EQ_UINT(cases[i].u, eos_serialize_zigzag_encode(cases[i].s));
        EXPECT_EQ_INT(cases[i].s, eos_serialize_zigzag_decode(cases[i].u));
    }
}

TEST(writer_full_is_sticky_and_writes_nothing)
{
    uint8_t buf[8];
    memset(buf, 0xAA, sizeof buf);
    eos_serialize_writer_t w;
    eos_serialize_writer_init(&w, buf, 3);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_put_u16_be(&w, 0x0102));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_serialize_put_u16_be(&w, 0x0304));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_serialize_put_u8(&w, 5)); /* would fit, but sticky */
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_serialize_writer_seek(&w, 0));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_serialize_writer_skip(&w, 0));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_serialize_writer_status(&w));
    EXPECT_EQ_UINT(2, eos_serialize_writer_pos(&w));
    EXPECT_EQ_UINT(1, eos_serialize_writer_remaining(&w));
    EXPECT_EQ_UINT(0xAA, buf[2]);

    /* blob and TLV are all or nothing: no orphan header */
    for (size_t cap = 0; cap < 6; cap++) {
        eos_serialize_writer_init(&w, buf, cap);
        EXPECT_EQ_INT((cap < 4) ? EOS_ERR_FULL : EOS_OK, eos_serialize_put_blob(&w, "abc", 3));
        EXPECT_EQ_UINT((cap < 4) ? 0 : 4, eos_serialize_writer_length(&w));
        eos_serialize_writer_init(&w, buf, cap);
        EXPECT_EQ_INT((cap < 5) ? EOS_ERR_FULL : EOS_OK, eos_serialize_tlv_put(&w, 1, "ab", 2));
        EXPECT_EQ_UINT((cap < 5) ? 0 : 5, eos_serialize_writer_length(&w));
    }
}

TEST(writer_seek_skip_and_empty_buffer)
{
    uint8_t buf[8];
    memset(buf, 0xAA, sizeof buf);
    eos_serialize_writer_t w;
    eos_serialize_writer_init(&w, buf, sizeof buf);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_writer_skip(&w, 2)); /* placeholder for a length */
    EXPECT_EQ_INT(EOS_OK, eos_serialize_put_bytes(&w, "xyz", 3));
    EXPECT_EQ_UINT(0, eos_serialize_load_be16(buf));
    EXPECT_EQ_INT(EOS_OK, eos_serialize_writer_seek(&w, 0));
    EXPECT_EQ_INT(EOS_OK, eos_serialize_put_u16_be(&w, 3));
    EXPECT_EQ_UINT(5, eos_serialize_writer_length(&w));
    EXPECT_EQ_INT(EOS_OK, eos_serialize_writer_seek(&w, 5));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_serialize_writer_seek(&w, 6));

    eos_serialize_writer_init(&w, NULL, 0);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_put_bytes(&w, NULL, 0));
    EXPECT_EQ_INT(EOS_OK, eos_serialize_writer_skip(&w, 0));
    EXPECT_EQ_INT(EOS_ERR_FULL, eos_serialize_put_u8(&w, 1));
}

TEST(reader_truncation_seek_and_empty_buffer)
{
    static const uint8_t data[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    eos_serialize_reader_t r;
    for (size_t len = 0; len < 8; len++) {
        uint64_t v = 99;
        eos_serialize_reader_init(&r, data, len);
        EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_get_u64_le(&r, &v));
        EXPECT_EQ_UINT(0, v);
        EXPECT_EQ_UINT(0, eos_serialize_reader_pos(&r));
    }
    uint8_t x = 9, two[2] = {7, 7};
    const uint8_t *view;
    eos_serialize_reader_init(&r, data, 4);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_reader_skip(&r, 1));
    EXPECT_EQ_INT(EOS_OK, eos_serialize_get_bytes(&r, two, 2));
    EXPECT_EQ_UINT(2, two[0]);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_reader_seek(&r, 4));
    EXPECT_EQ_INT(EOS_OK, eos_serialize_reader_seek(&r, 2));
    EXPECT_EQ_INT(EOS_OK, eos_serialize_get_view(&r, &view, 2));
    EXPECT_EQ_PTR(data + 2, view);
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_get_bytes(&r, two, 1));
    EXPECT_EQ_UINT(2, two[0]); /* destination untouched */
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_reader_seek(&r, 0));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_get_u8(&r, &x));
    EXPECT_EQ_UINT(0, x);

    eos_serialize_reader_init(&r, data, 4);
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_serialize_reader_seek(&r, 5));
    eos_serialize_reader_init(&r, data, 4);
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_reader_skip(&r, SIZE_MAX)); /* no wrap-around */

    eos_serialize_reader_init(&r, NULL, 0);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_get_view(&r, &view, 0));
    EXPECT_NULL(view);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_get_bytes(&r, NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_get_u8(&r, &x));
}

TEST(blob_errors)
{
    static const uint8_t data[] = {3, 'a', 'b', 'c'};
    /* announces 2^32 + 1 bytes: must not be truncated to 1 on a 32-bit size_t */
    static const uint8_t huge[] = {0x81, 0x80, 0x80, 0x80, 0x10, 'z'};
    eos_serialize_reader_t r;
    const uint8_t *p;
    size_t n;
    for (size_t len = 0; len < sizeof data; len++) {
        eos_serialize_reader_init(&r, data, len);
        EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_get_blob(&r, &p, &n));
        EXPECT_NULL(p);
        EXPECT_EQ_UINT(0, n);
        EXPECT_EQ_UINT(0, eos_serialize_reader_pos(&r));
    }
    eos_serialize_reader_init(&r, data, sizeof data);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_get_blob(&r, &p, &n));
    ASSERT_EQ_UINT(3, n);
    EXPECT_EQ_MEM("abc", p, 3);
    eos_serialize_reader_init(&r, huge, sizeof huge);
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_serialize_get_blob(&r, &p, &n));
}

TEST(tlv_vector_and_every_truncation)
{
    static const uint8_t want[] = {0x07, 0x00, 0x02, 'h', 'i', 0x09, 0x00, 0x00};
    uint8_t buf[sizeof want];
    eos_serialize_writer_t w;
    eos_serialize_writer_init(&w, buf, sizeof buf);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_tlv_put(&w, 7, "hi", 2));
    EXPECT_EQ_INT(EOS_OK, eos_serialize_tlv_put(&w, 9, NULL, 0));
    EXPECT_EQ_MEM(want, buf, sizeof want);

    for (size_t len = 0; len <= sizeof want; len++) {
        eos_serialize_reader_t r;
        eos_serialize_tlv_t t;
        eos_status_t st;
        size_t count = 0;
        eos_serialize_reader_init(&r, want, len);
        while ((st = eos_serialize_tlv_next(&r, &t)) == EOS_OK) {
            count++;
        }
        const int boundary = (len == 0) || (len == 5) || (len == 8);
        EXPECT_EQ_INT(boundary ? EOS_ERR_NOT_FOUND : EOS_ERR_EMPTY, st);
        EXPECT_EQ_UINT((len >= 8) ? 2u : (len >= 5) ? 1u : 0u, count);
        EXPECT_EQ_UINT((len >= 8) ? 8u : (len >= 5) ? 5u : 0u, eos_serialize_reader_pos(&r));
        EXPECT_NULL(t.value);
    }
}

TEST(tlv_size_limit)
{
    static uint8_t value[0x10000], buf[0x10000 + 8];
    eos_serialize_writer_t w;
    eos_serialize_reader_t r;
    eos_serialize_tlv_t t;
    value[0xFFFE] = 0x5A;
    eos_serialize_writer_init(&w, buf, sizeof buf);
    EXPECT_EQ_INT(EOS_OK, eos_serialize_tlv_put(&w, 1, value, 0xFFFF));
    eos_serialize_reader_init(&r, buf, eos_serialize_writer_length(&w));
    ASSERT_EQ_INT(EOS_OK, eos_serialize_tlv_next(&r, &t));
    EXPECT_EQ_UINT(0xFFFF, t.length);
    EXPECT_EQ_UINT(0x5A, t.value[0xFFFE]);
    eos_serialize_writer_init(&w, buf, sizeof buf);
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_serialize_tlv_put(&w, 1, value, 0x10000));
    EXPECT_EQ_UINT(0, eos_serialize_writer_length(&w));
}

TEST(argument_errors)
{
    uint8_t buf[4] = {0};
    uint8_t u8 = 1;
    uint64_t u64 = 1;
    size_t n;
    const uint8_t *p;
    eos_serialize_writer_t w;
    eos_serialize_reader_t r;
    eos_serialize_tlv_t t;

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_writer_init(NULL, buf, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_writer_init(&w, NULL, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_put_u8(&w, 1)); /* stays unusable */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_writer_status(NULL));
    EXPECT_EQ_UINT(0, eos_serialize_writer_pos(NULL));
    EXPECT_EQ_UINT(0, eos_serialize_writer_length(NULL));
    EXPECT_EQ_UINT(0, eos_serialize_writer_remaining(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_writer_seek(NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_writer_skip(NULL, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_put_u32_le(NULL, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_put_bytes(NULL, buf, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_put_blob(NULL, buf, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_tlv_put(NULL, 1, buf, 1));
    eos_serialize_writer_init(&w, buf, 4);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_put_bytes(&w, NULL, 1));
    eos_serialize_writer_init(&w, buf, 4);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_put_blob(&w, NULL, 1));
    eos_serialize_writer_init(&w, buf, 4);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_tlv_put(&w, 1, NULL, 1));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_reader_init(NULL, buf, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_reader_init(&r, NULL, 4));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_get_u8(&r, &u8));
    EXPECT_EQ_UINT(0, u8);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_reader_status(NULL));
    EXPECT_EQ_UINT(0, eos_serialize_reader_pos(NULL));
    EXPECT_EQ_UINT(0, eos_serialize_reader_remaining(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_reader_seek(NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_reader_skip(NULL, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_get_u64_be(NULL, &u64));
    EXPECT_EQ_UINT(0, u64);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_get_bytes(NULL, buf, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_get_view(NULL, &p, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_get_uvarint(NULL, &u64));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_get_blob(NULL, &p, &n));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_tlv_next(NULL, &t));

    /* a NULL output is reported and remembered */
#define EXPECT_NULL_OUT(call)                                                \
    do {                                                                     \
        eos_serialize_reader_init(&r, buf, 4);                               \
        EXPECT_EQ_INT(EOS_ERR_ARG, (call));                                  \
        EXPECT_EQ_INT(EOS_ERR_ARG, eos_serialize_reader_status(&r));         \
    } while (0)
    EXPECT_NULL_OUT(eos_serialize_get_u8(&r, NULL));
    EXPECT_NULL_OUT(eos_serialize_get_i8(&r, NULL));
    EXPECT_NULL_OUT(eos_serialize_get_u16_le(&r, NULL));
    EXPECT_NULL_OUT(eos_serialize_get_f32_be(&r, NULL));
    EXPECT_NULL_OUT(eos_serialize_get_bytes(&r, NULL, 1));
    EXPECT_NULL_OUT(eos_serialize_get_view(&r, NULL, 1));
    EXPECT_NULL_OUT(eos_serialize_get_uvarint(&r, NULL));
    EXPECT_NULL_OUT(eos_serialize_get_svarint(&r, NULL));
    EXPECT_NULL_OUT(eos_serialize_get_blob(&r, NULL, &n));
    EXPECT_NULL_OUT(eos_serialize_get_blob(&r, &p, NULL));
    EXPECT_NULL_OUT(eos_serialize_tlv_next(&r, NULL));
#undef EXPECT_NULL_OUT
}

/*
 * Model: a list of the values that were written. Each round writes random fields until the
 * buffer refuses one, reads them back, then decodes a truncated copy (in an exactly-sized
 * array, so AddressSanitizer would see any over-read).
 */
#define MAX_FIELDS 64
TEST(random_round_trip)
{
    for (int round = 0; round < 2000; round++) {
        uint8_t buf[200];
        uint64_t val[MAX_FIELDS];
        unsigned kind[MAX_FIELDS];
        size_t end[MAX_FIELDS];
        size_t count = 0;
        const size_t cap = (size_t)(rng() % (sizeof buf + 1u));
        eos_serialize_writer_t w;
        eos_serialize_writer_init(&w, buf, cap);

        while (count < MAX_FIELDS) {
            const unsigned k = (unsigned)(rng() % 6u);
            const uint64_t v = rng() >> (rng() % 64u); /* all magnitudes */
            eos_status_t st;
            switch (k) {
            case 0: st = eos_serialize_put_u8(&w, (uint8_t)v); break;
            case 1: st = eos_serialize_put_u16_le(&w, (uint16_t)v); break;
            case 2: st = eos_serialize_put_u32_be(&w, (uint32_t)v); break;
            case 3: st = eos_serialize_put_u64_le(&w, v); break;
            case 4: st = eos_serialize_put_uvarint(&w, v); break;
            default: st = eos_serialize_put_svarint(&w, eos_serialize_to_signed(v)); break;
            }
            if (st != EOS_OK) {
                ASSERT_EQ_INT(EOS_ERR_FULL, st);
                break;
            }
            val[count] = (k == 0) ? (uint8_t)v : (k == 1) ? (uint16_t)v
                                  : (k == 2)              ? (uint32_t)v
                                                          : v;
            kind[count] = k;
            end[count] = eos_serialize_writer_length(&w);
            count++;
        }

        const size_t len = eos_serialize_writer_length(&w);
        const size_t cut = (size_t)(rng() % (len + 1u));
        for (int pass = 0; pass < 2; pass++) {
            const size_t n = (pass == 0) ? len : cut;
            uint8_t exact[200];
            uint8_t *start = exact + sizeof exact - n; /* ends at the end of the array */
            memcpy(start, buf, n);
            eos_serialize_reader_t r;
            eos_serialize_reader_init(&r, start, n);
            for (size_t i = 0; i < count; i++) {
                uint64_t got = 0;
                uint8_t a;
                uint16_t b;
                uint32_t c;
                int64_t s;
                eos_status_t st;
                switch (kind[i]) {
                case 0: st = eos_serialize_get_u8(&r, &a); got = a; break;
                case 1: st = eos_serialize_get_u16_le(&r, &b); got = b; break;
                case 2: st = eos_serialize_get_u32_be(&r, &c); got = c; break;
                case 3: st = eos_serialize_get_u64_le(&r, &got); break;
                case 4: st = eos_serialize_get_uvarint(&r, &got); break;
                default:
                    st = eos_serialize_get_svarint(&r, &s);
                    got = (st == EOS_OK) ? (uint64_t)s : 0u;
                    break;
                }
                ASSERT_EQ_INT((end[i] <= n) ? EOS_OK : EOS_ERR_EMPTY, st);
                ASSERT_EQ_UINT((end[i] <= n) ? val[i] : 0u, got);
            }
        }
    }
}

int main(void)
{
    RUN_TEST(load_store_byte_order);
    RUN_TEST(cursor_vectors_signed_and_float);
    RUN_TEST(float_bit_patterns_survive);
    RUN_TEST(varint_vectors);
    RUN_TEST(varint_rejects_bad_input);
    RUN_TEST(zigzag);
    RUN_TEST(writer_full_is_sticky_and_writes_nothing);
    RUN_TEST(writer_seek_skip_and_empty_buffer);
    RUN_TEST(reader_truncation_seek_and_empty_buffer);
    RUN_TEST(blob_errors);
    RUN_TEST(tlv_vector_and_every_truncation);
    RUN_TEST(tlv_size_limit);
    RUN_TEST(argument_errors);
    RUN_TEST(random_round_trip);
    return UTEST_REPORT();
}
