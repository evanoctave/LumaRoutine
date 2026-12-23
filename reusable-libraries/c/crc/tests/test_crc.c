/* Tests for eos_crc: catalogue check values, a second (long-division) model, errors. */
#include "utest.h"

#include "eos/checksum.h"
#include "eos/crc.h"

static const char CHECK[] = "123456789";

/* xorshift32: a tiny seeded generator, so every run sees the same "random" cases. */
static uint32_t rng_state = 0xC0FFEE01u;
static uint32_t rng(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

/*
 * The reference model is the textbook definition, deliberately unlike the library's loops:
 * lay the message out as a bit string, append `width` zeros, XOR `init` onto the first `width`
 * bits, and do long division one bit at a time.
 */
static uint32_t model_crc(const eos_crc_params_t *p, const uint8_t *data, size_t len)
{
    static uint8_t bits[8 * 300 + 32];
    size_t n = 0;
    for (size_t i = 0; i < len; i++) {
        for (unsigned b = 0; b < 8u; b++) {
            const unsigned shift = p->refin ? b : 7u - b;
            bits[n++] = (uint8_t)((data[i] >> shift) & 1u);
        }
    }
    for (unsigned i = 0; i < p->width; i++) {
        bits[n++] = 0;
    }
    for (unsigned i = 0; i < p->width; i++) {
        bits[i] = (uint8_t)(bits[i] ^ ((p->init >> (p->width - 1u - i)) & 1u));
    }
    const uint32_t mask = (p->width == 32u) ? UINT32_MAX : ((1u << p->width) - 1u);
    uint32_t rem = 0;
    for (size_t i = 0; i < n; i++) {
        const uint32_t top = (rem >> (p->width - 1u)) & 1u;
        rem = ((rem << 1) | bits[i]) & mask;
        if (top != 0u) {
            rem ^= p->poly;
        }
    }
    if (p->refout) {
        uint32_t r = 0;
        for (unsigned i = 0; i < p->width; i++) {
            r |= ((rem >> i) & 1u) << (p->width - 1u - i);
        }
        rem = r;
    }
    return rem ^ p->xorout;
}

struct expected {
    const eos_crc_preset_t *preset;
    uint32_t check;
};

static const struct expected EXPECTED[] = {
    {&eos_crc_8_smbus, 0xF4u},
    {&eos_crc_8_maxim, 0xA1u},
    {&eos_crc_15_can, 0x059Eu},
    {&eos_crc_16_ccitt_false, 0x29B1u},
    {&eos_crc_16_xmodem, 0x31C3u},
    {&eos_crc_16_kermit, 0x2189u},
    {&eos_crc_16_modbus, 0x4B37u},
    {&eos_crc_16_arc, 0xBB3Du},
    {&eos_crc_32_iso_hdlc, 0xCBF43926u},
    {&eos_crc_32c, 0xE3069283u},
    {&eos_crc_32_iso_hdlc_nibble, 0xCBF43926u},
};
#define N_PRESETS (sizeof EXPECTED / sizeof EXPECTED[0])

TEST(check_values_bitwise_table_and_model)
{
    for (size_t i = 0; i < N_PRESETS; i++) {
        const eos_crc_preset_t *p = EXPECTED[i].preset;
        uint32_t a = 0, b = 0;
        EXPECT_EQ_INT(EOS_OK, eos_crc_compute(&p->params, CHECK, 9, &a));
        EXPECT_EQ_INT(EOS_OK, eos_crc_compute_table(p, CHECK, 9, &b));
        EXPECT_EQ_UINT(EXPECTED[i].check, a);
        EXPECT_EQ_UINT(EXPECTED[i].check, b);
        EXPECT_EQ_UINT(EXPECTED[i].check, p->check);
        EXPECT_EQ_UINT(EXPECTED[i].check, model_crc(&p->params, (const uint8_t *)CHECK, 9));
    }
}

TEST(const_tables_match_generated_tables)
{
    for (size_t i = 0; i < N_PRESETS; i++) {
        const eos_crc_preset_t *p = EXPECTED[i].preset;
        uint32_t ram[256];
        ASSERT_EQ_INT(EOS_OK, eos_crc_table_generate(&p->params, ram));
        for (unsigned j = 0; j < 256u; j++) {
            if (p->kind == EOS_CRC_TABLE_U8) {
                EXPECT_EQ_UINT(ram[j], ((const uint8_t *)p->table)[j]);
            } else if (p->kind == EOS_CRC_TABLE_U16) {
                EXPECT_EQ_UINT(ram[j], ((const uint16_t *)p->table)[j]);
            } else if (p->kind == EOS_CRC_TABLE_U32) {
                EXPECT_EQ_UINT(ram[j], ((const uint32_t *)p->table)[j]);
            }
        }
    }
}

TEST(every_byte_value_and_split_point)
{
    uint8_t data[256];
    for (unsigned i = 0; i < 256u; i++) {
        data[i] = (uint8_t)i;
    }
    for (size_t i = 0; i < N_PRESETS; i++) {
        const eos_crc_preset_t *p = EXPECTED[i].preset;
        const uint32_t want = model_crc(&p->params, data, sizeof data);
        for (size_t split = 0; split <= sizeof data; split++) {
            eos_crc_t c;
            uint32_t got = 0;
            ASSERT_EQ_INT(EOS_OK, eos_crc_init_table(&c, p));
            EXPECT_EQ_INT(EOS_OK, eos_crc_update(&c, data, split));
            EXPECT_EQ_INT(EOS_OK, eos_crc_update(&c, data + split, sizeof data - split));
            EXPECT_EQ_INT(EOS_OK, eos_crc_final(&c, &got));
            EXPECT_EQ_UINT(want, got);
        }
    }
}

TEST(random_parameters_against_model)
{
    uint8_t data[300];
    uint32_t ram[256];
    for (int iter = 0; iter < 3000; iter++) {
        eos_crc_params_t p;
        p.width = (uint8_t)(1u + (rng() % 32u));
        const uint32_t mask = (p.width == 32u) ? UINT32_MAX : ((1u << p.width) - 1u);
        p.refin = (rng() & 1u) != 0u;
        p.refout = (rng() & 1u) != 0u;
        p.poly = rng() & mask;
        p.init = rng() & mask;
        p.xorout = rng() & mask;
        const size_t len = rng() % (sizeof data + 1u);
        for (size_t i = 0; i < len; i++) {
            data[i] = (uint8_t)rng();
        }
        const uint32_t want = model_crc(&p, data, len);

        uint32_t got = 0;
        ASSERT_EQ_INT(EOS_OK, eos_crc_compute(&p, data, len, &got));
        ASSERT_EQ_UINT(want, got);

        if (p.refin || (p.width >= 8u)) {
            const eos_crc_preset_t user = {NULL, p, EOS_CRC_TABLE_U32, ram, 0u};
            ASSERT_EQ_INT(EOS_OK, eos_crc_table_generate(&p, ram));
            ASSERT_EQ_INT(EOS_OK, eos_crc_compute_table(&user, data, len, &got));
            ASSERT_EQ_UINT(want, got);
        } else {
            ASSERT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_crc_table_generate(&p, ram));
        }
    }
}

TEST(final_is_nondestructive_and_reset_restarts)
{
    eos_crc_t c;
    uint32_t a = 0, b = 0;
    ASSERT_EQ_INT(EOS_OK, eos_crc_init_table(&c, &eos_crc_16_modbus));
    EXPECT_EQ_INT(EOS_OK, eos_crc_update(&c, "1234", 4));
    EXPECT_EQ_INT(EOS_OK, eos_crc_final(&c, &a));
    EXPECT_EQ_INT(EOS_OK, eos_crc_update(&c, "56789", 5));
    EXPECT_EQ_INT(EOS_OK, eos_crc_final(&c, &b));
    EXPECT_EQ_UINT(0x4B37u, b);
    EXPECT_EQ_INT(EOS_OK, eos_crc_reset(&c));
    EXPECT_EQ_INT(EOS_OK, eos_crc_update(&c, "1234", 4));
    EXPECT_EQ_INT(EOS_OK, eos_crc_final(&c, &b));
    EXPECT_EQ_UINT(a, b);
}

TEST(empty_input)
{
    uint32_t v = 1;
    EXPECT_EQ_INT(EOS_OK, eos_crc_compute(&eos_crc_32_iso_hdlc.params, NULL, 0, &v));
    EXPECT_EQ_UINT(0u, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_compute_table(&eos_crc_16_ccitt_false, NULL, 0, &v));
    EXPECT_EQ_UINT(0xFFFFu, v);
}

TEST(crc_argument_errors)
{
    eos_crc_t c;
    eos_crc_t zeroed = {0};
    uint32_t v = 0x55u;
    uint32_t ram[256];
    const eos_crc_params_t good = eos_crc_8_smbus.params;
    eos_crc_params_t bad = good;

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init(NULL, &good));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init(&c, NULL));
    bad.width = 0;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init(&c, &bad));
    bad.width = 33;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init(&c, &bad));
    bad = good;
    bad.poly = 0x100u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init(&c, &bad));
    bad = good;
    bad.init = 0x100u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init(&c, &bad));
    bad = good;
    bad.xorout = 0x100u;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_compute(&bad, CHECK, 9, &v));

    EXPECT_EQ_INT(EOS_ERR_STATE, eos_crc_update(&zeroed, CHECK, 9));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_crc_final(&zeroed, &v));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_crc_reset(&zeroed));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_reset(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_update(NULL, CHECK, 9));
    ASSERT_EQ_INT(EOS_OK, eos_crc_init(&c, &good));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_update(&c, NULL, 1));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_final(&c, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_final(NULL, &v));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_compute(&good, CHECK, 9, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_compute(&good, NULL, 9, &v));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_compute_table(NULL, CHECK, 9, &v));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_compute_table(&eos_crc_8_smbus, CHECK, 9, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init_table(NULL, &eos_crc_8_smbus));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_table_generate(NULL, ram));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_table_generate(&good, NULL));
    EXPECT_EQ_UINT(0x55u, v); /* no failing call wrote the output */
}

TEST(table_layout_errors)
{
    eos_crc_t c;
    eos_crc_preset_t p = eos_crc_32_iso_hdlc;

    p.table = NULL;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init_table(&c, &p));
    p = eos_crc_32_iso_hdlc;
    p.kind = EOS_CRC_TABLE_NONE; /* table present but declared absent */
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init_table(&c, &p));
    p.table = NULL; /* a consistent "no table" preset is the bitwise engine */
    EXPECT_EQ_INT(EOS_OK, eos_crc_init_table(&c, &p));
    p = eos_crc_32_iso_hdlc;
    p.kind = (eos_crc_table_kind_t)99;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_init_table(&c, &p));
    p.kind = EOS_CRC_TABLE_U8;
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_crc_init_table(&c, &p));
    p.kind = EOS_CRC_TABLE_U16;
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_crc_init_table(&c, &p));
    p = eos_crc_16_xmodem;
    p.kind = EOS_CRC_TABLE_NIBBLE; /* MSB-first cannot use the reflected nibble loop */
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_crc_init_table(&c, &p));
    p = eos_crc_8_smbus;
    p.params.width = 7;
    p.params.poly = 0x09u;
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, eos_crc_init_table(&c, &p));
}

TEST(sum_and_xor)
{
    static const uint8_t d[] = {0x01, 0x02, 0xFF, 0x80};
    uint8_t v = 0;
    EXPECT_EQ_INT(EOS_OK, eos_crc_sum8(d, sizeof d, &v));
    EXPECT_EQ_UINT(0x82u, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_xor8(d, sizeof d, &v));
    EXPECT_EQ_UINT(0x7Cu, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_sum8(NULL, 0, &v));
    EXPECT_EQ_UINT(0u, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_xor8(NULL, 0, &v));
    EXPECT_EQ_UINT(0u, v);
}

TEST(fletcher16_vectors_and_model)
{
    uint16_t v = 0;
    EXPECT_EQ_INT(EOS_OK, eos_crc_fletcher16("abcde", 5, &v));
    EXPECT_EQ_UINT(0xC8F0u, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_fletcher16("abcdef", 6, &v));
    EXPECT_EQ_UINT(0x2057u, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_fletcher16("abcdefgh", 8, &v));
    EXPECT_EQ_UINT(0x0627u, v);

    static uint8_t big[5000];
    memset(big, 0xFF, sizeof big); /* largest possible addends */
    for (int iter = 0; iter < 200; iter++) {
        const size_t len = (iter == 0) ? sizeof big : rng() % sizeof big;
        uint32_t a = 0, b = 0;
        for (size_t i = 0; i < len; i++) {
            a = (a + big[i]) % 255u;
            b = (b + a) % 255u;
        }
        EXPECT_EQ_INT(EOS_OK, eos_crc_fletcher16(big, len, &v));
        EXPECT_EQ_UINT((b << 8) | a, v);
        big[rng() % sizeof big] = (uint8_t)rng();
    }
}

TEST(internet_checksum)
{
    /* The worked example in RFC 1071 section 3: the one's-complement sum is 0xDDF2. */
    uint8_t d[10] = {0x00, 0x01, 0xf2, 0x03, 0xf4, 0xf5, 0xf6, 0xf7, 0, 0};
    uint16_t v = 0;
    EXPECT_EQ_INT(EOS_OK, eos_crc_internet(d, 8, &v));
    EXPECT_EQ_UINT(0x220Du, v);
    d[8] = 0x22;
    d[9] = 0x0D;
    EXPECT_EQ_INT(EOS_OK, eos_crc_internet(d, 10, &v));
    EXPECT_EQ_UINT(0u, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_internet(d, 1, &v)); /* odd length: 0x0000 */
    EXPECT_EQ_UINT(0xFFFFu, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_internet(d + 2, 1, &v)); /* padded to 0xF200 */
    EXPECT_EQ_UINT(0x0DFFu, v);
    EXPECT_EQ_INT(EOS_OK, eos_crc_internet(NULL, 0, &v));
    EXPECT_EQ_UINT(0xFFFFu, v);

    static uint8_t big[2001];
    for (int iter = 0; iter < 300; iter++) {
        const size_t len = rng() % (sizeof big + 1u);
        uint64_t sum = 0; /* model: add everything, fold the carries at the end */
        for (size_t i = 0; i < len; i++) {
            big[i] = (uint8_t)((iter % 2 == 0) ? 0xFFu : rng());
            sum += (uint64_t)big[i] << ((i % 2u == 0u) ? 8 : 0);
        }
        while ((sum >> 16) != 0u) {
            sum = (sum & 0xFFFFu) + (sum >> 16);
        }
        EXPECT_EQ_INT(EOS_OK, eos_crc_internet(big, len, &v));
        EXPECT_EQ_UINT((uint16_t)~sum, v);
    }
}

TEST(checksum_argument_errors)
{
    uint8_t a = 7;
    uint16_t b = 7;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_sum8(NULL, 1, &a));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_sum8("x", 1, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_xor8(NULL, 1, &a));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_xor8("x", 1, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_fletcher16(NULL, 1, &b));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_fletcher16("x", 1, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_internet(NULL, 1, &b));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_crc_internet("x", 1, NULL));
    EXPECT_EQ_UINT(7u, a);
    EXPECT_EQ_UINT(7u, b);
}

int main(void)
{
    RUN_TEST(check_values_bitwise_table_and_model);
    RUN_TEST(const_tables_match_generated_tables);
    RUN_TEST(every_byte_value_and_split_point);
    RUN_TEST(random_parameters_against_model);
    RUN_TEST(final_is_nondestructive_and_reset_restarts);
    RUN_TEST(empty_input);
    RUN_TEST(crc_argument_errors);
    RUN_TEST(table_layout_errors);
    RUN_TEST(sum_and_xor);
    RUN_TEST(fletcher16_vectors_and_model);
    RUN_TEST(internet_checksum);
    RUN_TEST(checksum_argument_errors);
    return UTEST_REPORT();
}
