#include "crc32.h"

/* Bitwise implementation: an image is checked once per flashing cycle, so 8 shifts per
 * byte are irrelevant and a 1 KiB table would only be one more thing to get wrong. */
uint32_t crc32_update(uint32_t crc, const void *data, size_t len)
{
    const uint8_t *p = data;

    crc = ~crc;
    while (len-- > 0) {
        crc ^= *p++;
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}
