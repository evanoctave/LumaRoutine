/*
 * type_punning.c - the defined ways to look at the bytes of an object.
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(float) == sizeof(uint32_t), "float must be 32 bits");

/* memcpy copies the representation; compilers turn it into one move. */
static uint32_t float_bits(float f)
{
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

/* Reading a union member other than the last one stored is allowed in C
 * (not in C++): the stored bytes are reinterpreted as the new type. */
static uint32_t float_bits_union(float f)
{
    union { float f; uint32_t u; } pun;
    pun.f = f;
    return pun.u;
}

/* Any object may be read through unsigned char. Building the value from bytes
 * is also independent of the host's alignment rules and byte order. */
static uint32_t load_le32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int main(void)
{
    unsigned char wire[5] = {0xAA, 0x78, 0x56, 0x34, 0x12};

    printf("float_bits(1.0f)       = 0x%08" PRIX32 "\n", float_bits(1.0f));
    printf("float_bits_union(-2.f) = 0x%08" PRIX32 "\n", float_bits_union(-2.0f));
    /* wire + 1 is misaligned for uint32_t, which byte access does not care about. */
    printf("load_le32(wire + 1)    = 0x%08" PRIX32 "\n", load_le32(wire + 1));
    return 0;
}
