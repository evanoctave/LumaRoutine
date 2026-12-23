/** @file evring.h
 *  Lock-free ring of log records for one producer and one consumer.
 *  head and tail are free-running counters; the slot index is the counter modulo the size.
 */
#ifndef EVRING_H
#define EVRING_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EVRING_SLOTS 256u               /* power of two */

typedef struct {
    uint32_t num;                       /**< sample number or fault transition number */
    int16_t  a, b;                      /**< sample: rpm, current in mA */
    uint8_t  type;                      /**< REC_SAMPLE or REC_FAULT */
    uint8_t  code;                      /**< fault code; 0 for samples */
    uint16_t check;                     /**< checksum over the other fields */
} record_t;

typedef struct {
    /* written by the producer */
    _Atomic size_t head;
    size_t         tail_cache;          /**< last tail seen, to leave the consumer's line alone */
    size_t         high_water;          /**< deepest fill level observed */
    /* written by the consumer */
    _Atomic size_t tail;
    size_t         head_cache;
    record_t       slot[EVRING_SLOTS];
} evring_t;

void evring_init(evring_t *r);
/** Producer side. @return false if the ring is full. */
bool evring_push(evring_t *r, const record_t *rec);
/** Consumer side. @return false if the ring is empty. */
bool evring_pop(evring_t *r, record_t *out);

#endif /* EVRING_H */
