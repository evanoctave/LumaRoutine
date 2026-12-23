/* Host harness: stands in for the UART peripheral. Exit status 0 only if the counts are right. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "telemetry.h"

#define FRAMES        100u
#define PAYLOAD_LEN   5u
#define CORRUPT_FRAME 70u /* one frame is damaged "on the wire" */
#define BURST         7u  /* bytes that arrive between two passes of the main loop */

static void drain(ring_t *r, parser_t *p)
{
    uint8_t b;
    while (ring_pop(r, &b)) {
        parser_feed(p, b);
    }
}

int main(void)
{
    static ring_t ring;
    static parser_t parser;
    uint32_t sent = 0u;
    uint32_t dropped = 0u;

    for (uint32_t f = 0u; f < FRAMES; f++) {
        uint8_t frame[PAYLOAD_LEN + 3u];
        uint8_t sum = (uint8_t)PAYLOAD_LEN;

        frame[0] = FRAME_SOF;
        frame[1] = (uint8_t)PAYLOAD_LEN;
        for (uint32_t i = 0u; i < PAYLOAD_LEN; i++) {
            frame[2u + i] = (uint8_t)(f + i);
            sum = (uint8_t)(sum + frame[2u + i]);
        }
        frame[2u + PAYLOAD_LEN] = sum;
        if (f == CORRUPT_FRAME) {
            frame[3] ^= 0x01u;
        }
        for (size_t i = 0u; i < sizeof frame; i++) {
            if (!ring_push(&ring, frame[i])) {
                dropped++;
            }
            if (++sent % BURST == 0u) {
                drain(&ring, &parser);
            }
        }
        if (f % 10u == 9u) {
            drain(&ring, &parser);
            printf("after frame %3" PRIu32 ": good=%3" PRIu32 " bad=%3" PRIu32 " dropped=%" PRIu32 "\n",
                   f, parser.good, parser.bad, dropped);
        }
    }
    drain(&ring, &parser);
    printf("final: good=%" PRIu32 " bad=%" PRIu32 " (expected good=%u bad=1)\n",
           parser.good, parser.bad, FRAMES - 1u);
    return (parser.good == FRAMES - 1u && parser.bad == 1u) ? EXIT_SUCCESS : EXIT_FAILURE;
}
