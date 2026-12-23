/* Reference solution for the lab. Read it after your version passes. */
#include "bitlab.h"

unsigned bl_longest_run(uint32_t x)
{
    unsigned n = 0u;
    for (; x != 0u; n++) {
        x &= x << 1;          /* every run of ones gets one bit shorter */
    }
    return n;
}

int bl_highest_set(uint32_t x)
{
    int n = -1;
    for (; x != 0u; x >>= 1) {
        n++;
    }
    return n;
}

uint32_t bl_swap_nibbles(uint32_t x)
{
    return ((x >> 4) & 0x0F0F0F0Fu) | ((x & 0x0F0F0F0Fu) << 4);
}

bool bl_is_contiguous_mask(uint32_t m)
{
    /* Adding the lowest set bit carries through a single run and leaves at
     * most the one bit above it, which shares nothing with m. */
    return m != 0u && ((m + (m & (0u - m))) & m) == 0u;
}

int32_t bl_sign_extend(uint32_t value, unsigned width)
{
    if (width < 1u || width > 32u) {
        return 0;
    }
    uint32_t sign = UINT32_C(1) << (width - 1u);
    int32_t low = (int32_t)(value & (sign - 1u));   /* always representable */
    if ((value & sign) == 0u) {
        return low;
    }
    /* low - 2^(width-1), in two steps so that width 32 cannot overflow */
    return low - (int32_t)(sign - 1u) - 1;
}

static uint32_t low_mask(unsigned width)
{
    return width >= 32u ? UINT32_MAX : (UINT32_C(1) << width) - 1u;
}

bl_status bl_layout_check(const bl_field *f, size_t n)
{
    if (f == NULL) {
        return n == 0u ? BL_OK : BL_ERR_ARG;
    }
    uint32_t used = 0u;
    for (size_t i = 0; i < n; i++) {
        /* written so that no addition can wrap */
        if (f[i].width < 1u || f[i].width > 32u ||
            f[i].pos > 32u - f[i].width) {
            return BL_ERR_LAYOUT;
        }
        uint32_t m = low_mask(f[i].width) << f[i].pos;
        if ((used & m) != 0u) {
            return BL_ERR_LAYOUT;
        }
        used |= m;
    }
    return BL_OK;
}

static bool in_range(const bl_field *f, int64_t v)
{
    int64_t span = INT64_C(1) << f->width;          /* at most 2^32 */
    int64_t min = f->is_signed ? -(span / 2) : 0;
    int64_t max = f->is_signed ? span / 2 - 1 : span - 1;
    return v >= min && v <= max;
}

bl_status bl_pack(const bl_field *f, size_t n, const int64_t *values,
                  uint32_t *word)
{
    if (n != 0u && (f == NULL || values == NULL || word == NULL)) {
        return BL_ERR_ARG;
    }
    bl_status s = bl_layout_check(f, n);
    if (s != BL_OK || n == 0u) {
        return s;
    }
    uint32_t result = *word;                        /* commit only at end */
    for (size_t i = 0; i < n; i++) {
        if (!in_range(&f[i], values[i])) {
            return BL_ERR_RANGE;
        }
        uint32_t m = low_mask(f[i].width);
        /* int64 -> uint32 reduces modulo 2^32: two's complement bits */
        uint32_t raw = (uint32_t)values[i] & m;
        result = (result & ~(m << f[i].pos)) | (raw << f[i].pos);
    }
    *word = result;
    return BL_OK;
}

bl_status bl_unpack(const bl_field *f, size_t n, uint32_t word,
                    int64_t *values)
{
    if (n != 0u && (f == NULL || values == NULL)) {
        return BL_ERR_ARG;
    }
    bl_status s = bl_layout_check(f, n);
    if (s != BL_OK) {
        return s;
    }
    for (size_t i = 0; i < n; i++) {
        uint32_t raw = (word >> f[i].pos) & low_mask(f[i].width);
        values[i] = f[i].is_signed
                        ? (int64_t)bl_sign_extend(raw, f[i].width)
                        : (int64_t)raw;
    }
    return BL_OK;
}

uint32_t bl_rmw_value(uint32_t current, uint32_t w1c_mask,
                      uint32_t clear_mask, uint32_t set_bits)
{
    /* Writing 0 to a w1c bit is harmless, so drop them all from `current`. */
    return (current & ~(clear_mask | w1c_mask)) | set_bits;
}

void bl_bw_init(bl_bitwriter *w, uint8_t *buf, size_t cap_bytes)
{
    w->buf = buf;
    w->cap_bytes = cap_bytes;
    w->nbits = 0u;
}

bool bl_bw_put(bl_bitwriter *w, uint32_t value, unsigned n)
{
    if (n < 1u || n > 32u || value > low_mask(n) ||
        n > w->cap_bytes * 8u - w->nbits) {
        return false;
    }
    while (n-- > 0u) {
        size_t byte = w->nbits / 8u;
        unsigned shift = 7u - (unsigned)(w->nbits % 8u);
        if (shift == 7u) {
            w->buf[byte] = 0u;           /* first touch: discard old data */
        }
        w->buf[byte] = (uint8_t)(w->buf[byte] | ((value >> n) & 1u) << shift);
        w->nbits++;
    }
    return true;
}
