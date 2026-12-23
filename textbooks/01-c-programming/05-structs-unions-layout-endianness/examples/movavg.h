/** Opaque moving-average filter. Callers cannot see or depend on its members. */
#ifndef MOVAVG_H
#define MOVAVG_H

#include <stddef.h>
#include <stdint.h>

struct movavg; /* incomplete type: size unknown outside movavg.c */

/** Claim a filter from a static pool. window is 1..8. NULL if invalid or exhausted. */
struct movavg *movavg_acquire(size_t window);

/** Return a filter to the pool. NULL is ignored. */
void movavg_release(struct movavg *f);

/** Add a sample and return the mean of the most recent samples (truncated). */
int32_t movavg_push(struct movavg *f, int16_t sample);

#endif
