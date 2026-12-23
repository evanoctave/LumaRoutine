#include "telemetry.h"

static int ring_count(const ring_t *r)
{
    /* The subtraction is done in int; convert back to uint8_t so it is modulo 256. */
    return (uint8_t)(r->head - r->tail);
}

int ring_push(ring_t *r, uint8_t byte)
{
    if (ring_count(r) == (int)RING_SIZE) {
        return 0;
    }
    r->data[r->head % RING_SIZE] = byte;
    r->head++;
    return 1;
}

int ring_pop(ring_t *r, uint8_t *byte)
{
    if (ring_count(r) <= 0) {
        return 0;
    }
    *byte = r->data[r->tail % RING_SIZE];
    r->tail++;
    return 1;
}

void parser_feed(parser_t *p, uint8_t byte)
{
    switch (p->state) {
    case WAIT_SOF:
        if (byte == FRAME_SOF) {
            p->state = WAIT_LEN;
        }
        break;
    case WAIT_LEN:
        if (byte == 0u || byte > MAX_PAYLOAD) {
            p->bad++;
            p->state = WAIT_SOF;
            break;
        }
        p->len = byte;
        p->got = 0u;
        p->sum = byte; /* per-frame state is initialised where the frame starts */
        p->state = IN_PAYLOAD;
        break;
    case IN_PAYLOAD:
        p->payload[p->got++] = byte;
        p->sum = (uint8_t)(p->sum + byte);
        if (p->got == p->len) {
            p->state = WAIT_CHK;
        }
        break;
    case WAIT_CHK:
        if (byte == p->sum) {
            p->good++;
        } else {
            p->bad++;
        }
        p->state = WAIT_SOF;
        break;
    }
}
