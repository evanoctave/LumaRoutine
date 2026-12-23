/* Parity, sums and CRCs, with the standard "123456789" check values. */
#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "bittricks.h"

static uint8_t sum8(const uint8_t *p, size_t n)
{
    uint8_t s = 0;
    while (n-- > 0) {
        s = (uint8_t)(s + *p++);
    }
    return s;
}

/* CRC-8, polynomial x^8+x^2+x+1 (0x07), init 0, MSB first, no final XOR. */
static uint8_t crc8(const uint8_t *p, size_t n)
{
    uint8_t crc = 0;
    while (n-- > 0) {
        crc ^= *p++;
        for (int bit = 0; bit < 8; bit++) {
            unsigned shifted = (unsigned)crc << 1;
            if (crc & 0x80u) {
                shifted ^= 0x07u;            /* subtract the polynomial */
            }
            crc = (uint8_t)shifted;
        }
    }
    return crc;
}

/* CRC-32 (IEEE 802.3), reflected: LSB first, polynomial 0xEDB88320. */
static uint32_t crc32_bitwise(const uint8_t *p, size_t n)
{
    uint32_t crc = UINT32_MAX;
    while (n-- > 0) {
        crc ^= *p++;
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

static uint32_t table[256];

static void crc32_make_table(void)
{
    for (uint32_t i = 0; i < 256u; i++) {
        uint32_t c = i;
        for (int bit = 0; bit < 8; bit++) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
        table[i] = c;
    }
}

static uint32_t crc32_table(const uint8_t *p, size_t n)
{
    uint32_t crc = UINT32_MAX;
    while (n-- > 0) {
        crc = (crc >> 8) ^ table[(crc ^ *p++) & 0xFFu];
    }
    return ~crc;
}

int main(void)
{
    const uint8_t check[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    const uint8_t good[] = {0x10, 0x20, 0x30, 0x40};
    const uint8_t swapped[] = {0x10, 0x30, 0x20, 0x40};

    crc32_make_table();
    printf("CRC-8  check  : 0x%02X\n", (unsigned)crc8(check, sizeof check));
    printf("CRC-32 bitwise: 0x%08" PRIX32 "\n",
           crc32_bitwise(check, sizeof check));
    printf("CRC-32 table  : 0x%08" PRIX32 "\n",
           crc32_table(check, sizeof check));
    printf("parity(0x07)  : %u\n", parity32(0x07u));
    printf("sum8 good/swapped : 0x%02X 0x%02X\n",
           (unsigned)sum8(good, 4), (unsigned)sum8(swapped, 4));
    printf("crc8 good/swapped : 0x%02X 0x%02X\n",
           (unsigned)crc8(good, 4), (unsigned)crc8(swapped, 4));
    return 0;
}
