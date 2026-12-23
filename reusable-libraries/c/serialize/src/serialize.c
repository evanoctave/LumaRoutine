/* Writer, reader, varint and TLV. See include/eos/serialize.h for the contract. */
#include "eos/serialize.h"

#include <float.h>
#include <string.h>

/* The float functions copy the object representation into an integer of the same size. */
_Static_assert(sizeof(float) == 4 && FLT_MANT_DIG == 24, "float must be IEEE-754 binary32");
_Static_assert(sizeof(double) == 8 && DBL_MANT_DIG == 53, "double must be IEEE-754 binary64");

/* ---- writer -------------------------------------------------------------------------------- */

eos_status_t eos_serialize_writer_init(eos_serialize_writer_t *w, void *buf, size_t cap)
{
    if (w == NULL) {
        return EOS_ERR_ARG;
    }
    const int bad = (buf == NULL) && (cap != 0u);
    w->buf = buf;
    w->cap = bad ? 0u : cap;
    w->pos = 0u;
    w->len = 0u;
    w->err = bad ? EOS_ERR_ARG : EOS_OK;
    return w->err;
}

eos_status_t eos_serialize_writer_status(const eos_serialize_writer_t *w)
{
    return (w == NULL) ? EOS_ERR_ARG : w->err;
}

size_t eos_serialize_writer_pos(const eos_serialize_writer_t *w)
{
    return (w == NULL) ? 0u : w->pos;
}

size_t eos_serialize_writer_length(const eos_serialize_writer_t *w)
{
    return (w == NULL) ? 0u : w->len;
}

size_t eos_serialize_writer_remaining(const eos_serialize_writer_t *w)
{
    return (w == NULL) ? 0u : (w->cap - w->pos);
}

static eos_status_t writer_fail(eos_serialize_writer_t *w, eos_status_t why)
{
    if (w->err == EOS_OK) {
        w->err = why;
    }
    return w->err;
}

/* The one place that bounds-checks and advances: every write goes through it. */
static eos_status_t claim(eos_serialize_writer_t *w, size_t n, uint8_t **at)
{
    *at = NULL;
    if (w == NULL) {
        return EOS_ERR_ARG;
    }
    if (w->err != EOS_OK) {
        return w->err;
    }
    if (n > (w->cap - w->pos)) { /* never `pos + n > cap`, which can wrap */
        return writer_fail(w, EOS_ERR_FULL);
    }
    if (n != 0u) { /* buf may be NULL when cap is 0 */
        *at = w->buf + w->pos;
        w->pos += n;
        if (w->pos > w->len) {
            w->len = w->pos;
        }
    }
    return EOS_OK;
}

eos_status_t eos_serialize_writer_seek(eos_serialize_writer_t *w, size_t pos)
{
    if (w == NULL) {
        return EOS_ERR_ARG;
    }
    if (w->err != EOS_OK) {
        return w->err;
    }
    if (pos > w->len) {
        return writer_fail(w, EOS_ERR_RANGE);
    }
    w->pos = pos;
    return EOS_OK;
}

eos_status_t eos_serialize_writer_skip(eos_serialize_writer_t *w, size_t n)
{
    uint8_t *at;
    const eos_status_t st = claim(w, n, &at);
    if (at != NULL) {
        memset(at, 0, n);
    }
    return st;
}

eos_status_t eos_serialize_put_bytes(eos_serialize_writer_t *w, const void *data, size_t n)
{
    if (w == NULL) {
        return EOS_ERR_ARG;
    }
    if ((data == NULL) && (n != 0u)) {
        return writer_fail(w, EOS_ERR_ARG);
    }
    uint8_t *at;
    const eos_status_t st = claim(w, n, &at);
    if (at != NULL) {
        memcpy(at, data, n);
    }
    return st;
}

eos_status_t eos_serialize_put_u8(eos_serialize_writer_t *w, uint8_t v)
{
    return eos_serialize_put_bytes(w, &v, 1u);
}

/* Encode into a local, then append: one bounds-check path for every width and byte order. */
#define DEFINE_PUT_UINT(bits, order)                                                  \
    eos_status_t eos_serialize_put_u##bits##_##order(eos_serialize_writer_t *w,       \
                                                     uint##bits##_t v)                \
    {                                                                                 \
        uint8_t tmp[(bits) / 8];                                                      \
        eos_serialize_store_##order##bits(tmp, v);                                    \
        return eos_serialize_put_bytes(w, tmp, sizeof tmp);                           \
    }                                                                                 \
    eos_status_t eos_serialize_put_i##bits##_##order(eos_serialize_writer_t *w,       \
                                                     int##bits##_t v)                 \
    {                                                                                 \
        /* signed to unsigned conversion is defined: modulo 2^N, i.e. two's compl. */ \
        return eos_serialize_put_u##bits##_##order(w, (uint##bits##_t)v);             \
    }

DEFINE_PUT_UINT(16, le)
DEFINE_PUT_UINT(16, be)
DEFINE_PUT_UINT(32, le)
DEFINE_PUT_UINT(32, be)
DEFINE_PUT_UINT(64, le)
DEFINE_PUT_UINT(64, be)

eos_status_t eos_serialize_put_i8(eos_serialize_writer_t *w, int8_t v)
{
    return eos_serialize_put_u8(w, (uint8_t)v);
}

#define DEFINE_PUT_FLOAT(name, type, bits, order)                                   \
    eos_status_t eos_serialize_put_##name##_##order(eos_serialize_writer_t *w, type v) \
    {                                                                               \
        uint##bits##_t raw;                                                         \
        memcpy(&raw, &v, sizeof raw);                                               \
        return eos_serialize_put_u##bits##_##order(w, raw);                         \
    }

DEFINE_PUT_FLOAT(f32, float, 32, le)
DEFINE_PUT_FLOAT(f32, float, 32, be)
DEFINE_PUT_FLOAT(f64, double, 64, le)
DEFINE_PUT_FLOAT(f64, double, 64, be)

static size_t encode_uvarint(uint8_t out[EOS_SERIALIZE_VARINT_MAX], uint64_t v)
{
    size_t n = 0u;
    while (v >= 0x80u) {
        out[n++] = (uint8_t)((v & 0x7Fu) | 0x80u); /* high bit: more bytes follow */
        v >>= 7;
    }
    out[n++] = (uint8_t)v;
    return n;
}

eos_status_t eos_serialize_put_uvarint(eos_serialize_writer_t *w, uint64_t v)
{
    uint8_t tmp[EOS_SERIALIZE_VARINT_MAX];
    const size_t n = encode_uvarint(tmp, v);
    return eos_serialize_put_bytes(w, tmp, n);
}

eos_status_t eos_serialize_put_svarint(eos_serialize_writer_t *w, int64_t v)
{
    return eos_serialize_put_uvarint(w, eos_serialize_zigzag_encode(v));
}

/* Header and payload must both fit before either is written. */
static eos_status_t put_record(eos_serialize_writer_t *w, const uint8_t *head, size_t head_len,
                               const void *data, size_t n)
{
    if (w == NULL) {
        return EOS_ERR_ARG;
    }
    if (w->err != EOS_OK) {
        return w->err;
    }
    if ((data == NULL) && (n != 0u)) {
        return writer_fail(w, EOS_ERR_ARG);
    }
    const size_t room = w->cap - w->pos;
    if ((head_len > room) || (n > (room - head_len))) {
        return writer_fail(w, EOS_ERR_FULL);
    }
    (void)eos_serialize_put_bytes(w, head, head_len);
    return eos_serialize_put_bytes(w, data, n);
}

eos_status_t eos_serialize_put_blob(eos_serialize_writer_t *w, const void *data, size_t n)
{
    uint8_t head[EOS_SERIALIZE_VARINT_MAX];
    const size_t head_len = encode_uvarint(head, n);
    return put_record(w, head, head_len, data, n);
}

/* ---- reader -------------------------------------------------------------------------------- */

eos_status_t eos_serialize_reader_init(eos_serialize_reader_t *r, const void *buf, size_t len)
{
    if (r == NULL) {
        return EOS_ERR_ARG;
    }
    const int bad = (buf == NULL) && (len != 0u);
    r->buf = buf;
    r->len = bad ? 0u : len;
    r->pos = 0u;
    r->err = bad ? EOS_ERR_ARG : EOS_OK;
    return r->err;
}

eos_status_t eos_serialize_reader_status(const eos_serialize_reader_t *r)
{
    return (r == NULL) ? EOS_ERR_ARG : r->err;
}

size_t eos_serialize_reader_pos(const eos_serialize_reader_t *r)
{
    return (r == NULL) ? 0u : r->pos;
}

size_t eos_serialize_reader_remaining(const eos_serialize_reader_t *r)
{
    return (r == NULL) ? 0u : (r->len - r->pos);
}

static eos_status_t reader_fail(eos_serialize_reader_t *r, eos_status_t why)
{
    if (r->err == EOS_OK) {
        r->err = why;
    }
    return r->err;
}

eos_status_t eos_serialize_get_view(eos_serialize_reader_t *r, const uint8_t **out, size_t n)
{
    if (out != NULL) {
        *out = NULL;
    }
    if (r == NULL) {
        return EOS_ERR_ARG;
    }
    if (r->err != EOS_OK) {
        return r->err;
    }
    if (out == NULL) {
        return reader_fail(r, EOS_ERR_ARG);
    }
    if (n > (r->len - r->pos)) {
        return reader_fail(r, EOS_ERR_EMPTY);
    }
    if (r->buf != NULL) { /* NULL only for an empty input, where n is 0 */
        *out = r->buf + r->pos;
    }
    r->pos += n;
    return EOS_OK;
}

eos_status_t eos_serialize_reader_seek(eos_serialize_reader_t *r, size_t pos)
{
    if (r == NULL) {
        return EOS_ERR_ARG;
    }
    if (r->err != EOS_OK) {
        return r->err;
    }
    if (pos > r->len) {
        return reader_fail(r, EOS_ERR_RANGE);
    }
    r->pos = pos;
    return EOS_OK;
}

eos_status_t eos_serialize_reader_skip(eos_serialize_reader_t *r, size_t n)
{
    const uint8_t *unused;
    return eos_serialize_get_view(r, &unused, n);
}

eos_status_t eos_serialize_get_bytes(eos_serialize_reader_t *r, void *dst, size_t n)
{
    if (r == NULL) {
        return EOS_ERR_ARG;
    }
    if ((dst == NULL) && (n != 0u)) {
        return reader_fail(r, EOS_ERR_ARG);
    }
    const uint8_t *src;
    const eos_status_t st = eos_serialize_get_view(r, &src, n);
    if ((st == EOS_OK) && (n != 0u)) {
        memcpy(dst, src, n);
    }
    return st;
}

/* Fetch n <= 8 bytes into tmp, or zeros on failure, so decoders need no error branch. */
static eos_status_t take(eos_serialize_reader_t *r, const void *out, uint8_t tmp[8], size_t n)
{
    memset(tmp, 0, 8u);
    if (r == NULL) {
        return EOS_ERR_ARG;
    }
    if (out == NULL) {
        return reader_fail(r, EOS_ERR_ARG);
    }
    return eos_serialize_get_bytes(r, tmp, n);
}

eos_status_t eos_serialize_get_u8(eos_serialize_reader_t *r, uint8_t *out)
{
    uint8_t tmp[8];
    const eos_status_t st = take(r, out, tmp, 1u);
    if (out != NULL) {
        *out = tmp[0];
    }
    return st;
}

#define DEFINE_GET_UINT(bits, order)                                              \
    eos_status_t eos_serialize_get_u##bits##_##order(eos_serialize_reader_t *r,   \
                                                     uint##bits##_t *out)         \
    {                                                                             \
        uint8_t tmp[8];                                                           \
        const eos_status_t st = take(r, out, tmp, (bits) / 8);                    \
        if (out != NULL) {                                                        \
            *out = eos_serialize_load_##order##bits(tmp);                         \
        }                                                                         \
        return st;                                                                \
    }

DEFINE_GET_UINT(16, le)
DEFINE_GET_UINT(16, be)
DEFINE_GET_UINT(32, le)
DEFINE_GET_UINT(32, be)
DEFINE_GET_UINT(64, le)
DEFINE_GET_UINT(64, be)

/* intN_t is two's complement with no padding, so memcpy of the unsigned bits is exact. */
#define DEFINE_GET_VIA_BITS(name, type, bits, suffix)                                  \
    eos_status_t eos_serialize_get_##name##suffix(eos_serialize_reader_t *r, type *out) \
    {                                                                                  \
        uint##bits##_t raw;                                                            \
        const eos_status_t st =                                                        \
            eos_serialize_get_u##bits##suffix(r, (out != NULL) ? &raw : NULL);         \
        if (out != NULL) {                                                             \
            memcpy(out, &raw, sizeof raw);                                             \
        }                                                                              \
        return st;                                                                     \
    }

DEFINE_GET_VIA_BITS(i8, int8_t, 8, )
DEFINE_GET_VIA_BITS(i16, int16_t, 16, _le)
DEFINE_GET_VIA_BITS(i16, int16_t, 16, _be)
DEFINE_GET_VIA_BITS(i32, int32_t, 32, _le)
DEFINE_GET_VIA_BITS(i32, int32_t, 32, _be)
DEFINE_GET_VIA_BITS(i64, int64_t, 64, _le)
DEFINE_GET_VIA_BITS(i64, int64_t, 64, _be)
DEFINE_GET_VIA_BITS(f32, float, 32, _le)
DEFINE_GET_VIA_BITS(f32, float, 32, _be)
DEFINE_GET_VIA_BITS(f64, double, 64, _le)
DEFINE_GET_VIA_BITS(f64, double, 64, _be)

eos_status_t eos_serialize_get_uvarint(eos_serialize_reader_t *r, uint64_t *out)
{
    if (out != NULL) {
        *out = 0u;
    }
    if (r == NULL) {
        return EOS_ERR_ARG;
    }
    if (r->err != EOS_OK) {
        return r->err;
    }
    if (out == NULL) {
        return reader_fail(r, EOS_ERR_ARG);
    }

    uint64_t value = 0u;
    for (size_t i = 0u; i < EOS_SERIALIZE_VARINT_MAX; i++) {
        if (i >= (r->len - r->pos)) {
            return reader_fail(r, EOS_ERR_EMPTY);
        }
        const uint8_t byte = r->buf[r->pos + i];
        /* The tenth byte holds bit 63 only: anything else, continuation included, is too big. */
        if ((i == (EOS_SERIALIZE_VARINT_MAX - 1u)) && (byte > 1u)) {
            return reader_fail(r, EOS_ERR_OVERFLOW);
        }
        value |= (uint64_t)(byte & 0x7Fu) << (7u * i);
        if ((byte & 0x80u) == 0u) {
            /* One value, one encoding: a zero final byte adds nothing. */
            if ((byte == 0u) && (i != 0u)) {
                return reader_fail(r, EOS_ERR_FORMAT);
            }
            r->pos += i + 1u; /* consume only on success */
            *out = value;
            return EOS_OK;
        }
    }
    return reader_fail(r, EOS_ERR_OVERFLOW); /* unreachable: the tenth-byte test returns first */
}

eos_status_t eos_serialize_get_svarint(eos_serialize_reader_t *r, int64_t *out)
{
    uint64_t raw = 0u;
    const eos_status_t st = eos_serialize_get_uvarint(r, (out != NULL) ? &raw : NULL);
    if (out != NULL) {
        *out = eos_serialize_zigzag_decode(raw);
    }
    return st;
}

eos_status_t eos_serialize_get_blob(eos_serialize_reader_t *r, const uint8_t **out, size_t *n)
{
    if (out != NULL) {
        *out = NULL;
    }
    if (n != NULL) {
        *n = 0u;
    }
    if (r == NULL) {
        return EOS_ERR_ARG;
    }
    if (r->err != EOS_OK) {
        return r->err;
    }
    if ((out == NULL) || (n == NULL)) {
        return reader_fail(r, EOS_ERR_ARG);
    }

    const size_t start = r->pos;
    uint64_t length = 0u;
    eos_status_t st = eos_serialize_get_uvarint(r, &length);
    /* Compare as u64 before narrowing: on a 32-bit target 2^32 + 1 must not become 1. */
    if ((st == EOS_OK) && (length > (uint64_t)(r->len - r->pos))) {
        st = reader_fail(r, EOS_ERR_EMPTY);
    }
    if (st == EOS_OK) {
        st = eos_serialize_get_view(r, out, (size_t)length);
        *n = (size_t)length;
    } else {
        r->pos = start;
    }
    return st;
}

/* ---- TLV ----------------------------------------------------------------------------------- */

eos_status_t eos_serialize_tlv_put(eos_serialize_writer_t *w, uint8_t type, const void *value,
                                   size_t len)
{
    if (w == NULL) {
        return EOS_ERR_ARG;
    }
    if (len > EOS_SERIALIZE_TLV_MAX_LEN) {
        return writer_fail(w, EOS_ERR_OVERFLOW);
    }
    uint8_t head[EOS_SERIALIZE_TLV_HEADER];
    head[0] = type;
    eos_serialize_store_be16(head + 1, (uint16_t)len);
    return put_record(w, head, sizeof head, value, len);
}

eos_status_t eos_serialize_tlv_next(eos_serialize_reader_t *r, eos_serialize_tlv_t *out)
{
    if (out != NULL) {
        out->type = 0u;
        out->length = 0u;
        out->value = NULL;
    }
    if (r == NULL) {
        return EOS_ERR_ARG;
    }
    if (r->err != EOS_OK) {
        return r->err;
    }
    if (out == NULL) {
        return reader_fail(r, EOS_ERR_ARG);
    }
    const size_t left = r->len - r->pos;
    if (left == 0u) {
        return EOS_ERR_NOT_FOUND; /* the normal end of a record stream */
    }
    if (left < EOS_SERIALIZE_TLV_HEADER) {
        return reader_fail(r, EOS_ERR_EMPTY);
    }
    const uint8_t *head = r->buf + r->pos;
    const uint16_t length = eos_serialize_load_be16(head + 1);
    if ((size_t)length > (left - EOS_SERIALIZE_TLV_HEADER)) {
        return reader_fail(r, EOS_ERR_EMPTY);
    }
    out->type = head[0];
    out->length = length;
    out->value = head + EOS_SERIALIZE_TLV_HEADER;
    r->pos += EOS_SERIALIZE_TLV_HEADER + (size_t)length;
    return EOS_OK;
}
