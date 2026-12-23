/**
 * @file checksum.h
 * @brief Simple (non-CRC) checksums: 8-bit sum, 8-bit XOR, Fletcher-16, Internet checksum.
 *
 * Cheaper and much weaker than a CRC; use them when a protocol you must speak requires them.
 * All functions are one-shot, O(len), freestanding, reentrant and ISR-safe.
 * Each returns EOS_ERR_ARG (leaving @p out untouched) if @p out is NULL, or if @p data is NULL
 * while @p len is not 0.
 */
#ifndef EOS_CHECKSUM_H
#define EOS_CHECKSUM_H

#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Sum of all bytes modulo 256. */
eos_status_t eos_crc_sum8(const void *data, size_t len, uint8_t *out);

/** @brief XOR of all bytes. NMEA 0183 applies this to the characters between '$' and '*'. */
eos_status_t eos_crc_xor8(const void *data, size_t len, uint8_t *out);

/**
 * @brief Fletcher-16 with modulus 255 and both sums starting at 0.
 *        The result is (second sum << 8) | first sum.
 */
eos_status_t eos_crc_fletcher16(const void *data, size_t len, uint16_t *out);

/**
 * @brief Internet checksum (RFC 1071): one's complement of the one's-complement sum of the data
 *        taken as big-endian 16-bit words, an odd last byte being padded with zero.
 *
 * Store the result big-endian. A block that contains its own correct checksum at an even offset
 * yields 0.
 */
eos_status_t eos_crc_internet(const void *data, size_t len, uint16_t *out);

#ifdef __cplusplus
}
#endif

#endif /* EOS_CHECKSUM_H */
