/* Telemetry receiver: an "ISR" feeds bytes into a ring buffer, the main loop parses frames. */
#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <stddef.h>
#include <stdint.h>

#define RING_SIZE   64u   /* power of two, smaller than the range of the uint8_t indices */
#define MAX_PAYLOAD 16u
#define FRAME_SOF   0xAAu /* frame: SOF, LEN, LEN payload bytes, CHK = sum(LEN, payload) mod 256 */

typedef struct {
    uint8_t data[RING_SIZE];
    uint8_t head; /* free-running write index */
    uint8_t tail; /* free-running read index */
} ring_t;

typedef enum { WAIT_SOF, WAIT_LEN, IN_PAYLOAD, WAIT_CHK } parser_state_t;

typedef struct {
    parser_state_t state;
    uint8_t len;
    uint8_t got;
    uint8_t sum;
    uint8_t payload[MAX_PAYLOAD];
    uint32_t good;
    uint32_t bad;
} parser_t;

/* Returns 1 if the byte was stored, 0 if the ring was full. Called from the RX interrupt. */
int ring_push(ring_t *r, uint8_t byte);
/* Returns 1 and writes *byte if a byte was available, else 0. Called from the main loop. */
int ring_pop(ring_t *r, uint8_t *byte);
/* Feed one received byte to the frame parser. */
void parser_feed(parser_t *p, uint8_t byte);

#endif
