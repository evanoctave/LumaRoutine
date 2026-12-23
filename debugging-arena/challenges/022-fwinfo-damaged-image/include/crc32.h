/** @file crc32.h  CRC-32 (IEEE 802.3, reflected, polynomial 0xEDB88320) as used by zlib and Ethernet. */
#ifndef CRC32_H
#define CRC32_H

#include <stddef.h>
#include <stdint.h>

/**
 * Continue a CRC-32 computation.
 * @param crc  0 for the first chunk, the previous return value for later chunks.
 * @return the CRC of everything fed so far (check value for "123456789" is 0xCBF43926).
 */
uint32_t crc32_update(uint32_t crc, const void *data, size_t len);

#endif /* CRC32_H */
