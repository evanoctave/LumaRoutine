/* Lab starter. This builds and runs, and `make test` fails until you implement it.
 * The requirements are in ../lab.md. */
#include "board.h"
#include "events.h"

void events_irq_init(void)
{
    /* TODO(lab): priorities for both sources; NVIC enable where one is needed. */
}

void events_record(event_source_t source, uint32_t value)
{
    /* TODO(lab): update the totals. */
    (void)source;
    (void)value;
}

void events_take(events_snapshot_t *out)
{
    /* TODO(lab): snapshot and reset. */
    *out = (events_snapshot_t){0};
}
