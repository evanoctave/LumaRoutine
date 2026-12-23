/*
 * A made-up weather-station report, 6 bytes on the wire, big-endian:
 *   byte 0     version[7:5] | kind[4:0]
 *   byte 1     flags[7:4]   | sequence[11:8]
 *   byte 2     sequence[7:0]
 *   byte 3     reserved, sent as 0
 *   bytes 4-5  temperature, signed, hundredths of a degree Celsius
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { REPORT_SIZE = 6, REPORT_VERSION = 1 };

struct report {
    unsigned kind;        /* 0..31   */
    unsigned flags;       /* 0..15   */
    unsigned sequence;    /* 0..4095 */
    int temperature_cc;   /* -32768..32767 */
};

static bool report_encode(uint8_t out[REPORT_SIZE], const struct report *r)
{
    if (r->kind > 31u || r->flags > 15u || r->sequence > 4095u ||
        r->temperature_cc < INT16_MIN || r->temperature_cc > INT16_MAX) {
        return false;
    }
    uint16_t t = (uint16_t)r->temperature_cc;   /* defined: modulo 65536 */
    out[0] = (uint8_t)((unsigned)REPORT_VERSION << 5 | r->kind);
    out[1] = (uint8_t)(r->flags << 4 | r->sequence >> 8);
    out[2] = (uint8_t)(r->sequence & 0xFFu);
    out[3] = 0u;
    out[4] = (uint8_t)(t >> 8);
    out[5] = (uint8_t)(t & 0xFFu);
    return true;
}

static bool report_decode(struct report *r, const uint8_t in[REPORT_SIZE])
{
    if ((in[0] >> 5) != REPORT_VERSION) {
        return false;                           /* unknown layout */
    }
    r->kind = in[0] & 0x1Fu;
    r->flags = in[1] >> 4;
    r->sequence = (in[1] & 0x0Fu) << 8 | in[2];
    unsigned t = (unsigned)in[4] << 8 | in[5];
    r->temperature_cc = t < 0x8000u ? (int)t : (int)t - 0x10000;
    return true;                                /* reserved byte ignored */
}

int main(void)
{
    const struct report tx = {3u, 0x9u, 0xABCu, -1250};
    uint8_t wire[REPORT_SIZE];
    struct report rx;
    if (!report_encode(wire, &tx) || !report_decode(&rx, wire)) {
        return 1;
    }
    printf("wire:");
    for (int i = 0; i < REPORT_SIZE; i++) {
        printf(" %02X", (unsigned)wire[i]);
    }
    printf("\nkind=%u flags=0x%X seq=%u temp=%d\n",
           rx.kind, rx.flags, rx.sequence, rx.temperature_cc);

    uint32_t probe = 0x11223344u;
    uint8_t mem[4];
    memcpy(mem, &probe, sizeof probe);
    printf("this host stores 0x11223344 as %02X %02X %02X %02X\n",
           (unsigned)mem[0], (unsigned)mem[1],
           (unsigned)mem[2], (unsigned)mem[3]);
    return 0;
}
