/* Solutions to exercises 3, 5-12 of tb-1-06, checked with assert(). */
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t low_mask(unsigned width)   /* 0..32 */
{
    return width >= 32u ? UINT32_MAX : (UINT32_C(1) << width) - 1u;
}

/* Exercise 3: the same expressions, parenthesised the way C parses them. */
static void ex3(void)
{
    uint8_t a = 200, b = 100, m = 0x0F;
    assert(a + b == 300);
    assert((uint8_t)(a + b) == 44);
    int not_m = ~m;
    assert(not_m == -16);
    assert((uint8_t)not_m == 0xF0);
    assert(not_m != 0xF0);
    assert((5u & (unsigned)(3u == 3u)) == 1u);
    assert((1 << (2 + 1)) == 8);
}

/* Exercise 5: rotate the low `w` bits, leave the rest alone. */
static uint32_t rotl_width(uint32_t x, unsigned w, unsigned n)
{
    if (w < 1u || w > 32u) {
        return x;
    }
    uint32_t mask = low_mask(w);
    uint32_t field = x & mask;
    n %= w;
    if (n != 0u) {                     /* so that w - n is below 32 */
        field = ((field << n) | (field >> (w - n))) & mask;
    }
    return (x & ~mask) | field;
}

/* Exercise 6: one read, one write, unsigned throughout, checked. */
static bool set_field(volatile uint32_t *reg, unsigned pos, unsigned width,
                      uint32_t val)
{
    if (width < 1u || width > 32u || pos > 32u - width ||
        val > low_mask(width)) {
        return false;
    }
    uint32_t tmp = *reg;
    tmp &= ~(low_mask(width) << pos);
    tmp |= val << pos;
    *reg = tmp;
    return true;
}

/* Exercise 7: the mask is computed in 64 bits, so nothing is lost. */
static uint64_t align_down64(uint64_t addr, uint32_t align)
{
    return addr & ~((uint64_t)align - 1u);
}

/* Exercise 8 */
static unsigned ring_count(uint8_t head, uint8_t tail)
{
    return (uint8_t)(head - tail);
}

/* Exercise 9: lowest start of n consecutive clear bits. */
static bool find_run(const uint32_t *words, size_t nbits, size_t n,
                     size_t *start)
{
    if (n == 0u) {
        return false;
    }
    size_t run = 0;
    for (size_t i = 0; i < nbits; i++) {
        uint32_t w = words[i / 32u];
        if (i % 32u == 0u && w == UINT32_MAX) {
            run = 0;                  /* skip a full word in one step */
            i += 31u;
            continue;
        }
        run = ((w >> (i % 32u)) & 1u) ? 0u : run + 1u;
        if (run == n) {
            *start = i + 1u - n;
            return true;
        }
    }
    return false;
}

/* Exercise 10 */
static int16_t sat16(int64_t v)
{
    return v > INT16_MAX ? INT16_MAX : v < INT16_MIN ? INT16_MIN : (int16_t)v;
}

static int64_t floor_div256(int64_t v)
{
    return v < 0 ? ~(~v >> 8) : v >> 8;
}

static int16_t q8_8_mul(int16_t a, int16_t b)
{
    int64_t p = (int64_t)a * b;              /* Q16.16 */
    return sat16(floor_div256(p + 128));     /* ties go toward +infinity */
}

static int16_t q8_8_from_milli(int32_t milli)
{
    int64_t scaled = (int64_t)milli * 256;
    int64_t half = scaled >= 0 ? 500 : -500; /* C division truncates to 0 */
    return sat16((scaled + half) / 1000);
}

/* Exercise 11 */
static uint8_t crc8(const uint8_t *p, size_t n)
{
    uint8_t crc = 0;
    while (n-- > 0u) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++) {
            unsigned s = (unsigned)crc << 1;
            crc = (uint8_t)((crc & 0x80u) ? s ^ 0x07u : s);
        }
    }
    return crc;
}

/* Exercise 12: 48 bits, most significant field first, sent big-endian. */
struct sample {
    unsigned event;        /* 0..200            */
    unsigned severity;     /* 0..3              */
    unsigned channel;      /* 0..11             */
    int temp_deci;         /* -400..1250, 0.1 C */
    unsigned battery_mv;   /* 0..5000           */
    unsigned seq;          /* 0..255            */
};

enum { SAMPLE_BYTES = 6, SAMPLE_VERSION = 1 };

static bool sample_encode(uint8_t out[SAMPLE_BYTES], const struct sample *s)
{
    if (s->event > 200u || s->severity > 3u || s->channel > 11u ||
        s->temp_deci < -400 || s->temp_deci > 1250 ||
        s->battery_mv > 5000u || s->seq > 255u) {
        return false;
    }
    uint64_t v = SAMPLE_VERSION;                            /*  2 bits */
    v = v << 8 | s->event;
    v = v << 2 | s->severity;
    v = v << 4 | s->channel;
    v = v << 11 | (uint64_t)(s->temp_deci + 400);           /* offset  */
    v = v << 12 | (s->battery_mv + 1u) / 2u;                /* 2 mV    */
    v = v << 8 | s->seq;
    v <<= 1;                                                /* reserved */
    for (int i = 0; i < SAMPLE_BYTES; i++) {
        out[i] = (uint8_t)(v >> (40 - 8 * i));
    }
    return true;
}

static uint32_t take(uint64_t v, unsigned *left, unsigned width)
{
    *left -= width;
    return (uint32_t)(v >> *left) & low_mask(width);
}

static bool sample_decode(struct sample *s, const uint8_t in[SAMPLE_BYTES])
{
    uint64_t v = 0;
    for (int i = 0; i < SAMPLE_BYTES; i++) {
        v = v << 8 | in[i];
    }
    unsigned left = 48u;
    if (take(v, &left, 2u) != SAMPLE_VERSION) {
        return false;
    }
    s->event = take(v, &left, 8u);
    s->severity = take(v, &left, 2u);
    s->channel = take(v, &left, 4u);
    uint32_t t = take(v, &left, 11u);
    uint32_t half_mv = take(v, &left, 12u);
    s->seq = take(v, &left, 8u);
    s->temp_deci = (int)t - 400;
    s->battery_mv = half_mv * 2u;
    return s->event <= 200u && s->channel <= 11u && t <= 1650u &&
           half_mv <= 2500u;
}

int main(void)
{
    ex3();

    assert(rotl_width(0xABCD1234u, 12u, 4u) == 0xABCD1342u);
    assert(rotl_width(0x80000001u, 32u, 1u) == 0x00000003u);
    assert(rotl_width(0x0000000Au, 4u, 4u) == 0x0000000Au);

    volatile uint32_t reg = 0xFFFFFFFFu;
    assert(set_field(&reg, 8u, 4u, 0x5u) && reg == 0xFFFFF5FFu);
    assert(!set_field(&reg, 8u, 4u, 0x10u) && reg == 0xFFFFF5FFu);
    assert(set_field(&reg, 0u, 32u, 7u) && reg == 7u);

    assert(align_down64(UINT64_C(0x123456789), 16u) == UINT64_C(0x123456780));

    assert(ring_count(3u, 250u) == 9u);

    const uint32_t map[3] = {0xFFFFFFFFu, 0x3FFFFFF7u, 0xFFFFFFF0u};
    size_t at = 0;
    assert(find_run(map, 96u, 1u, &at) && at == 35u);
    assert(find_run(map, 96u, 2u, &at) && at == 62u);
    assert(find_run(map, 96u, 6u, &at) && at == 62u);   /* crosses words */
    assert(!find_run(map, 96u, 7u, &at));
    assert(!find_run(map, 96u, 0u, &at));

    assert(q8_8_mul(640, -320) == -800);                /* 2.5 * -1.25 */
    assert(q8_8_mul(INT16_MIN, INT16_MIN) == INT16_MAX);
    assert(q8_8_from_milli(1500) == 384);
    assert(q8_8_from_milli(-2) == -1);                  /* -0.512 */
    assert(q8_8_from_milli(1000000) == INT16_MAX);

    const uint8_t one = 0x01u, top = 0x80u;
    assert(crc8(&one, 1) == 0x07u);
    assert(crc8(&top, 1) == 0x89u);

    const struct sample in = {200u, 2u, 11u, -400, 4999u, 255u};
    struct sample out;
    uint8_t wire[SAMPLE_BYTES];
    assert(sample_encode(wire, &in) && sample_decode(&out, wire));
    assert(out.event == 200u && out.severity == 2u && out.channel == 11u);
    assert(out.temp_deci == -400 && out.battery_mv == 5000u && out.seq == 255u);
    printf("wire:");
    for (int i = 0; i < SAMPLE_BYTES; i++) {
        printf(" %02X", (unsigned)wire[i]);
    }
    printf("\nall exercise solutions pass\n");
    return 0;
}
