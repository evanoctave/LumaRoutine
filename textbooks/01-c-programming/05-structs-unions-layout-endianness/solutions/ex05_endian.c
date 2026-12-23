#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void put_be24(uint8_t p[3], uint32_t v)
{
    p[0] = (uint8_t)(v >> 16);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)v;
}

static uint32_t get_be24(const uint8_t p[3])
{
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
}

static void put_le64(uint8_t p[8], uint64_t v)
{
    for (unsigned i = 0; i < 8; i++) {
        p[i] = (uint8_t)(v >> (8 * i));
    }
}

static uint64_t get_le64(const uint8_t p[8])
{
    uint64_t v = 0;
    for (unsigned i = 0; i < 8; i++) {
        v |= (uint64_t)p[i] << (8 * i);
    }
    return v;
}

static int32_t get_le_i32(const uint8_t p[4])
{
    uint32_t u = 0;
    for (unsigned i = 0; i < 4; i++) {
        u |= (uint32_t)p[i] << (8 * i);
    }
    /* For u > INT32_MAX: ~u is in 0..INT32_MAX, so both operations are exact. */
    return (u <= INT32_MAX) ? (int32_t)u : -(int32_t)~u - 1;
}

int main(void)
{
    uint8_t b[8];
    put_be24(b, 0xABCDEFu);
    assert(b[0] == 0xAB && b[2] == 0xEF && get_be24(b) == 0xABCDEFu);
    put_le64(b, 0x0102030405060708u);
    assert(b[0] == 8 && b[7] == 1 && get_le64(b) == 0x0102030405060708u);
    memcpy(b, "\xfe\xff\xff\xff", 4);
    assert(get_le_i32(b) == -2);
    memcpy(b, "\x00\x00\x00\x80", 4);
    assert(get_le_i32(b) == INT32_MIN);
    printf("ex05 ok\n");
    return 0;
}
