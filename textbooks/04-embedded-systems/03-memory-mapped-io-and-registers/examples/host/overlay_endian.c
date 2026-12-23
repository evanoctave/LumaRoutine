/* host/overlay_endian.c -- why a struct overlay is right for registers and wrong for wire
 * formats: an overlay reads bytes in the CPU's byte order. Registers are defined in the
 * CPU's byte order; a network or file header is defined in its own.
 *
 * Portable C11: memcpy() instead of a pointer cast, so there is no alignment or aliasing
 * problem in this file. (The misaligned-pointer bug is isolated in bug_unaligned_overlay.c.)
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct header {       /* 8 bytes, no padding */
    uint32_t length;  /* defined by the (imaginary) protocol as big-endian */
    uint16_t type;    /* big-endian */
    uint16_t flags;   /* big-endian */
};

static uint32_t load_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint16_t load_be16(const uint8_t *p)
{
    return (uint16_t)(((uint32_t)p[0] << 8) | (uint32_t)p[1]);
}

int main(void)
{
    /* length = 0x00000102 (258), type = 0x0003, flags = 0x8001, exactly as sent on the wire */
    const uint8_t wire[8] = { 0x00, 0x00, 0x01, 0x02, 0x00, 0x03, 0x80, 0x01 };
    const uint32_t probe = 0x11223344u;
    uint8_t first_byte;
    struct header overlay;

    memcpy(&first_byte, &probe, 1);
    printf("this CPU stores 0x11223344 with byte 0x%02X at the lowest address: %s-endian\n",
           (unsigned)first_byte, (first_byte == 0x44u) ? "little" : "big");

    memcpy(&overlay, wire, sizeof overlay); /* what a struct overlay would read */
    printf("overlay : length=0x%08lX type=0x%04X flags=0x%04X\n",
           (unsigned long)overlay.length, (unsigned)overlay.type, (unsigned)overlay.flags);
    printf("shifts  : length=0x%08lX type=0x%04X flags=0x%04X\n",
           (unsigned long)load_be32(&wire[0]), (unsigned)load_be16(&wire[4]),
           (unsigned)load_be16(&wire[6]));
    return 0;
}
