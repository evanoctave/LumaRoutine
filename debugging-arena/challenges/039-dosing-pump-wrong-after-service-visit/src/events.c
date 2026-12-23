/* Ring buffer of dosing events. */
#include "events.h"

static event_t  s_ring[EVENTS_CAPACITY];
static uint32_t s_next_sequence;   /* also the number of events ever added */

void events_clear(void)
{
    s_next_sequence = 0;
}

void events_add(uint16_t kind, uint32_t time_s, uint16_t volume_x10, uint32_t steps,
                const char *tag)
{
    event_t *e = &s_ring[s_next_sequence % EVENTS_CAPACITY];
    e->time_s = time_s;
    e->steps = steps;
    e->volume_x10 = volume_x10;
    e->kind = kind;
    e->sequence = s_next_sequence;

    unsigned i = 0;
    for (; i < sizeof e->tag && tag[i] != '\0'; i++) {
        e->tag[i] = tag[i];
    }
    for (; i < sizeof e->tag; i++) {
        e->tag[i] = '\0';
    }
    s_next_sequence++;
}

size_t events_count(void)
{
    return (s_next_sequence < EVENTS_CAPACITY) ? s_next_sequence : EVENTS_CAPACITY;
}

const event_t *events_recent(size_t age)
{
    if (age >= events_count()) {
        return 0;
    }
    return &s_ring[(s_next_sequence - 1u - age) % EVENTS_CAPACITY];
}
