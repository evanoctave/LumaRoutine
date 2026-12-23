/**
 * @file events.h
 * @brief Ring buffer of the most recent dosing events (kept in RAM for field service).
 */
#ifndef DOSER_EVENTS_H
#define DOSER_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#define EVENTS_CAPACITY 256u

enum event_kind {
    EVENT_BOOT = 0,
    EVENT_DOSE = 1,
    EVENT_REFUSED = 2
};

typedef struct {
    uint32_t time_s;       /**< seconds since boot */
    uint32_t steps;        /**< motor steps issued */
    uint16_t volume_x10;   /**< requested volume, 0.1 ml */
    uint16_t kind;         /**< enum event_kind */
    uint32_t sequence;     /**< running event number, from 0 */
    char     tag[8];       /**< batch tag, not necessarily NUL-terminated */
} event_t;

void events_clear(void);

/** Append an event; the oldest one is overwritten when the ring is full. */
void events_add(uint16_t kind, uint32_t time_s, uint16_t volume_x10, uint32_t steps,
                const char *tag);

/** Number of events held (at most EVENTS_CAPACITY). */
size_t events_count(void);

/** Event @p age steps back from the newest (0 = newest); NULL when there is none. */
const event_t *events_recent(size_t age);

#endif /* DOSER_EVENTS_H */
