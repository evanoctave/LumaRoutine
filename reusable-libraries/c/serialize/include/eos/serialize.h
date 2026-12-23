/**
 * @file serialize.h
 * @brief Alignment-safe, endianness-explicit binary encoding.
 *
 * Three layers, each usable alone:
 *  1. eos_serialize_load_* / store_*: fixed-width integers at any byte address (no checks);
 *  2. writer / reader cursors over a caller buffer, bounds-checked, with a sticky error;
 *  3. a minimal TLV format on top of the cursors.
 *
 * Sticky error: the first failure is remembered in the cursor. Every later operation on that
 * cursor does nothing and returns the same code, so a long sequence needs one check at the end.
 * A failed operation writes or consumes nothing; a failed get stores zero (or NULL) in its
 * outputs, so unchecked values are never indeterminate.
 *
 * Freestanding-safe apart from memcpy/memset. No dynamic allocation, no global state.
 * ISR-safe on a cursor that no other context is using; bulk calls are O(n).
 */
#ifndef EOS_SERIALIZE_H
#define EOS_SERIALIZE_H

#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Longest LEB128 encoding of a 64-bit value. */
#define EOS_SERIALIZE_VARINT_MAX 10u
/** Bytes in front of a TLV value: type (1) and big-endian length (2). */
#define EOS_SERIALIZE_TLV_HEADER 3u
/** Largest TLV value. */
#define EOS_SERIALIZE_TLV_MAX_LEN 0xFFFFu

/* ---- unchecked load / store: the caller guarantees the bytes exist ------------------------- */

/** @brief Read a little-endian u16 from 2 bytes at any alignment. */
static inline uint16_t eos_serialize_load_le16(const uint8_t *p)
{
    return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8));
}

/** @brief Read a big-endian u16 from 2 bytes at any alignment. */
static inline uint16_t eos_serialize_load_be16(const uint8_t *p)
{
    return (uint16_t)(((uint32_t)p[0] << 8) | (uint32_t)p[1]);
}

/** @brief Read a little-endian u32 from 4 bytes at any alignment. */
static inline uint32_t eos_serialize_load_le32(const uint8_t *p)
{
    /* Cast before shifting: uint8_t promotes to int, and 0x80 << 24 would overflow it. */
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

/** @brief Read a big-endian u32 from 4 bytes at any alignment. */
static inline uint32_t eos_serialize_load_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

/** @brief Read a little-endian u64 from 8 bytes at any alignment. */
static inline uint64_t eos_serialize_load_le64(const uint8_t *p)
{
    return (uint64_t)eos_serialize_load_le32(p) |
           ((uint64_t)eos_serialize_load_le32(p + 4) << 32);
}

/** @brief Read a big-endian u64 from 8 bytes at any alignment. */
static inline uint64_t eos_serialize_load_be64(const uint8_t *p)
{
    return ((uint64_t)eos_serialize_load_be32(p) << 32) |
           (uint64_t)eos_serialize_load_be32(p + 4);
}

/** @brief Write a u16 as 2 little-endian bytes. */
static inline void eos_serialize_store_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

/** @brief Write a u16 as 2 big-endian bytes. */
static inline void eos_serialize_store_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFFu);
}

/** @brief Write a u32 as 4 little-endian bytes. */
static inline void eos_serialize_store_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

/** @brief Write a u32 as 4 big-endian bytes. */
static inline void eos_serialize_store_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

/** @brief Write a u64 as 8 little-endian bytes. */
static inline void eos_serialize_store_le64(uint8_t *p, uint64_t v)
{
    eos_serialize_store_le32(p, (uint32_t)(v & 0xFFFFFFFFu));
    eos_serialize_store_le32(p + 4, (uint32_t)(v >> 32));
}

/** @brief Write a u64 as 8 big-endian bytes. */
static inline void eos_serialize_store_be64(uint8_t *p, uint64_t v)
{
    eos_serialize_store_be32(p, (uint32_t)(v >> 32));
    eos_serialize_store_be32(p + 4, (uint32_t)(v & 0xFFFFFFFFu));
}

/* ---- zigzag -------------------------------------------------------------------------------- */

/** @brief Map signed to unsigned so small magnitudes stay small: 0,-1,1,-2 -> 0,1,2,3. */
static inline uint64_t eos_serialize_zigzag_encode(int64_t v)
{
    return ((uint64_t)v << 1) ^ ((v < 0) ? UINT64_MAX : 0u);
}

/**
 * @brief Reinterpret two's-complement bits as signed. A plain cast is implementation-defined for
 *        values above INT64_MAX; this is fully portable and compiles to nothing.
 */
static inline int64_t eos_serialize_to_signed(uint64_t u)
{
    return (u <= (uint64_t)INT64_MAX) ? (int64_t)u : -(int64_t)(UINT64_MAX - u) - 1;
}

/** @brief Inverse of eos_serialize_zigzag_encode(). */
static inline int64_t eos_serialize_zigzag_decode(uint64_t u)
{
    return eos_serialize_to_signed((u >> 1) ^ (0u - (u & 1u)));
}

/* ---- writer -------------------------------------------------------------------------------- */

/** Write cursor over a caller-owned buffer. Members are private. */
typedef struct eos_serialize_writer {
    uint8_t *buf;
    size_t cap;
    size_t pos;       /* next byte to write */
    size_t len;       /* bytes of the message: highest position reached */
    eos_status_t err; /* sticky */
} eos_serialize_writer_t;

/**
 * @brief Attach a writer to a buffer. @p buf may be NULL only if @p cap is 0.
 * @return EOS_OK or EOS_ERR_ARG (the writer, if not NULL, is then left in the error state).
 */
eos_status_t eos_serialize_writer_init(eos_serialize_writer_t *w, void *buf, size_t cap);

/** @brief First error so far, EOS_OK if none, EOS_ERR_ARG for NULL. */
eos_status_t eos_serialize_writer_status(const eos_serialize_writer_t *w);
/** @brief Current position; 0 for NULL. */
size_t eos_serialize_writer_pos(const eos_serialize_writer_t *w);
/** @brief Message length (bytes to transmit): the furthest position written; 0 for NULL. */
size_t eos_serialize_writer_length(const eos_serialize_writer_t *w);
/** @brief Bytes that still fit after the current position; 0 for NULL. */
size_t eos_serialize_writer_remaining(const eos_serialize_writer_t *w);

/**
 * @brief Move to an already-written position, e.g. to patch a length field.
 *        Seek back to the length afterwards to keep appending.
 * @return EOS_OK; EOS_ERR_RANGE (sticky) if @p pos exceeds the message length.
 */
eos_status_t eos_serialize_writer_seek(eos_serialize_writer_t *w, size_t pos);
/** @brief Reserve @p n bytes, writing zeros so no stale memory is transmitted. */
eos_status_t eos_serialize_writer_skip(eos_serialize_writer_t *w, size_t n);

/** @name Fixed-width writes
 *  Return EOS_OK, EOS_ERR_FULL (sticky) if the value does not fit, the earlier sticky error,
 *  or EOS_ERR_ARG for a NULL writer. Signed values are two's complement; floats and doubles are
 *  the IEEE-754 bit pattern in the requested byte order.
 *  @{ */
eos_status_t eos_serialize_put_u8(eos_serialize_writer_t *w, uint8_t v);
eos_status_t eos_serialize_put_u16_le(eos_serialize_writer_t *w, uint16_t v);
eos_status_t eos_serialize_put_u16_be(eos_serialize_writer_t *w, uint16_t v);
eos_status_t eos_serialize_put_u32_le(eos_serialize_writer_t *w, uint32_t v);
eos_status_t eos_serialize_put_u32_be(eos_serialize_writer_t *w, uint32_t v);
eos_status_t eos_serialize_put_u64_le(eos_serialize_writer_t *w, uint64_t v);
eos_status_t eos_serialize_put_u64_be(eos_serialize_writer_t *w, uint64_t v);
eos_status_t eos_serialize_put_i8(eos_serialize_writer_t *w, int8_t v);
eos_status_t eos_serialize_put_i16_le(eos_serialize_writer_t *w, int16_t v);
eos_status_t eos_serialize_put_i16_be(eos_serialize_writer_t *w, int16_t v);
eos_status_t eos_serialize_put_i32_le(eos_serialize_writer_t *w, int32_t v);
eos_status_t eos_serialize_put_i32_be(eos_serialize_writer_t *w, int32_t v);
eos_status_t eos_serialize_put_i64_le(eos_serialize_writer_t *w, int64_t v);
eos_status_t eos_serialize_put_i64_be(eos_serialize_writer_t *w, int64_t v);
eos_status_t eos_serialize_put_f32_le(eos_serialize_writer_t *w, float v);
eos_status_t eos_serialize_put_f32_be(eos_serialize_writer_t *w, float v);
eos_status_t eos_serialize_put_f64_le(eos_serialize_writer_t *w, double v);
eos_status_t eos_serialize_put_f64_be(eos_serialize_writer_t *w, double v);
/** @} */

/**
 * @brief Append raw bytes. @p data may be NULL only if @p n is 0, and must not overlap the
 *        writer's buffer.
 */
eos_status_t eos_serialize_put_bytes(eos_serialize_writer_t *w, const void *data, size_t n);
/** @brief Append a length-prefixed byte string: varint length, then the bytes. All or nothing. */
eos_status_t eos_serialize_put_blob(eos_serialize_writer_t *w, const void *data, size_t n);
/** @brief Append an unsigned LEB128 varint (1 to 10 bytes). */
eos_status_t eos_serialize_put_uvarint(eos_serialize_writer_t *w, uint64_t v);
/** @brief Append a zigzag-mapped signed varint. */
eos_status_t eos_serialize_put_svarint(eos_serialize_writer_t *w, int64_t v);

/* ---- reader -------------------------------------------------------------------------------- */

/** Read cursor over a caller-owned buffer. Members are private. */
typedef struct eos_serialize_reader {
    const uint8_t *buf;
    size_t len;
    size_t pos;
    eos_status_t err; /* sticky */
} eos_serialize_reader_t;

/**
 * @brief Attach a reader to @p len received bytes. @p buf may be NULL only if @p len is 0.
 * @return EOS_OK or EOS_ERR_ARG (the reader, if not NULL, is then left in the error state).
 */
eos_status_t eos_serialize_reader_init(eos_serialize_reader_t *r, const void *buf, size_t len);

/** @brief First error so far, EOS_OK if none, EOS_ERR_ARG for NULL. */
eos_status_t eos_serialize_reader_status(const eos_serialize_reader_t *r);
/** @brief Bytes consumed; 0 for NULL. */
size_t eos_serialize_reader_pos(const eos_serialize_reader_t *r);
/** @brief Unread bytes; 0 for NULL. */
size_t eos_serialize_reader_remaining(const eos_serialize_reader_t *r);
/** @brief Move to @p pos (0..len). EOS_ERR_RANGE (sticky) beyond the end. */
eos_status_t eos_serialize_reader_seek(eos_serialize_reader_t *r, size_t pos);
/** @brief Discard @p n bytes. EOS_ERR_EMPTY (sticky) if fewer remain. */
eos_status_t eos_serialize_reader_skip(eos_serialize_reader_t *r, size_t n);

/** @name Fixed-width reads
 *  Return EOS_OK, EOS_ERR_EMPTY (sticky) if too few bytes remain, the earlier sticky error, or
 *  EOS_ERR_ARG for NULL (sticky when only @p out is NULL). On failure *out is zero.
 *  @{ */
eos_status_t eos_serialize_get_u8(eos_serialize_reader_t *r, uint8_t *out);
eos_status_t eos_serialize_get_u16_le(eos_serialize_reader_t *r, uint16_t *out);
eos_status_t eos_serialize_get_u16_be(eos_serialize_reader_t *r, uint16_t *out);
eos_status_t eos_serialize_get_u32_le(eos_serialize_reader_t *r, uint32_t *out);
eos_status_t eos_serialize_get_u32_be(eos_serialize_reader_t *r, uint32_t *out);
eos_status_t eos_serialize_get_u64_le(eos_serialize_reader_t *r, uint64_t *out);
eos_status_t eos_serialize_get_u64_be(eos_serialize_reader_t *r, uint64_t *out);
eos_status_t eos_serialize_get_i8(eos_serialize_reader_t *r, int8_t *out);
eos_status_t eos_serialize_get_i16_le(eos_serialize_reader_t *r, int16_t *out);
eos_status_t eos_serialize_get_i16_be(eos_serialize_reader_t *r, int16_t *out);
eos_status_t eos_serialize_get_i32_le(eos_serialize_reader_t *r, int32_t *out);
eos_status_t eos_serialize_get_i32_be(eos_serialize_reader_t *r, int32_t *out);
eos_status_t eos_serialize_get_i64_le(eos_serialize_reader_t *r, int64_t *out);
eos_status_t eos_serialize_get_i64_be(eos_serialize_reader_t *r, int64_t *out);
eos_status_t eos_serialize_get_f32_le(eos_serialize_reader_t *r, float *out);
eos_status_t eos_serialize_get_f32_be(eos_serialize_reader_t *r, float *out);
eos_status_t eos_serialize_get_f64_le(eos_serialize_reader_t *r, double *out);
eos_status_t eos_serialize_get_f64_be(eos_serialize_reader_t *r, double *out);
/** @} */

/** @brief Copy @p n bytes out. On failure @p dst is not modified. */
eos_status_t eos_serialize_get_bytes(eos_serialize_reader_t *r, void *dst, size_t n);
/**
 * @brief Borrow @p n bytes without copying: *out points into the reader's buffer and is valid
 *        only as long as that buffer. On failure *out is NULL.
 */
eos_status_t eos_serialize_get_view(eos_serialize_reader_t *r, const uint8_t **out, size_t n);
/**
 * @brief Read a length-prefixed byte string as a borrowed view. EOS_ERR_EMPTY if the announced
 *        length exceeds what remains. On failure nothing is consumed, *out is NULL, *n is 0.
 */
eos_status_t eos_serialize_get_blob(eos_serialize_reader_t *r, const uint8_t **out, size_t *n);
/**
 * @brief Read an unsigned LEB128 varint.
 * @return besides the usual codes: EOS_ERR_OVERFLOW if it does not fit 64 bits,
 *         EOS_ERR_FORMAT for a non-minimal encoding such as 80 00.
 */
eos_status_t eos_serialize_get_uvarint(eos_serialize_reader_t *r, uint64_t *out);
/** @brief Read a zigzag-mapped signed varint. */
eos_status_t eos_serialize_get_svarint(eos_serialize_reader_t *r, int64_t *out);

/* ---- TLV ----------------------------------------------------------------------------------- */

/** One decoded record; @p value borrows the reader's buffer. */
typedef struct eos_serialize_tlv {
    uint8_t type;
    uint16_t length;
    const uint8_t *value; /**< @p length bytes; do not dereference when length is 0. */
} eos_serialize_tlv_t;

/**
 * @brief Append one record. All or nothing.
 * @return writer codes, or EOS_ERR_OVERFLOW (sticky) if @p len exceeds 0xFFFF.
 */
eos_status_t eos_serialize_tlv_put(eos_serialize_writer_t *w, uint8_t type, const void *value,
                                   size_t len);

/**
 * @brief Take the next record.
 * @return EOS_OK; EOS_ERR_NOT_FOUND at a clean end of input (not sticky); EOS_ERR_EMPTY (sticky)
 *         for a truncated record, leaving the position at its first byte; EOS_ERR_ARG.
 *         @p out is zeroed on anything but EOS_OK.
 */
eos_status_t eos_serialize_tlv_next(eos_serialize_reader_t *r, eos_serialize_tlv_t *out);

#ifdef __cplusplus
}
#endif

#endif /* EOS_SERIALIZE_H */
