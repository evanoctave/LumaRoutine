/**
 * @file bridge.h
 * @brief The tracker's GPS bridge: receiver sentences in, compact uplink records out.
 *
 * One record per accepted sentence:
 *
 *     POS 123519 48.117300 11.516667 alt=545.4 sats=8 q=1      GGA with a fix
 *     NOPOS 123520 sats=0 q=0                                  GGA without a fix
 *     VEL 123519 speed=22.4 course=84.4 date=81226             RMC, status A
 *
 * The NOPOS record matters: it is how the server tells "tracker alive, no sky view" from
 * "tracker dead". RMC sentences with status V (void) produce no record and are counted.
 */
#ifndef BRIDGE_H
#define BRIDGE_H

#include <stdio.h>

#include "nmea.h"

typedef struct {
    unsigned long lines;          /**< lines fed */
    unsigned long positions;      /**< POS records written */
    unsigned long no_positions;   /**< NOPOS records written */
    unsigned long velocities;     /**< VEL records written */
    unsigned long void_rmc;       /**< RMC sentences with status V */
    unsigned long unsupported;    /**< valid sentences of other types (GSA, GSV, ...) */
    unsigned long rejected;       /**< bad checksum or malformed */
} bridge_t;

void bridge_init(bridge_t *b);

/** Process one line from the receiver; writes at most one record to @p out. */
void bridge_feed(bridge_t *b, const char *line, FILE *out);

/** Write the counters, one per line. */
void bridge_report(const bridge_t *b, FILE *out);

#endif /* BRIDGE_H */
