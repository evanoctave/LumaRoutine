/**
 * @file crc32.h
 * @brief CRC-32 (IEEE 802.3, reflected, polynomial 0xEDB88320) -- the one zlib and PNG use.
 */
#ifndef FWSCAN_CRC32_H
#define FWSCAN_CRC32_H

#include <stddef.h>
#include <stdint.h>

/** Start value for a new CRC computation. */
#define CRC32_INIT 0u

/**
 * Feed @p len bytes into a running CRC.
 * @param crc CRC32_INIT for the first chunk, the previous return value afterwards.
 * @return the CRC of everything fed so far (already finalised: usable as the result).
 */
uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len);

#endif /* FWSCAN_CRC32_H */
