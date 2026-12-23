/**
 * @file decode.h
 * @brief Turn logged CAN frames into readable lines of engineering values.
 */
#ifndef DECODE_H
#define DECODE_H

#include <stdio.h>

#include "candump.h"

/** Outcome of decoding one frame. */
typedef enum {
    DECODE_OK         = 0,   /**< one line was written to the output */
    DECODE_UNKNOWN_ID = 1,   /**< identifier not in the message database */
    DECODE_SHORT      = 2    /**< known identifier, but fewer data bytes than the message needs */
} decode_result_t;

/** Running totals for one log. Zero-initialise before the first call. */
typedef struct {
    unsigned long frames;            /**< frames handed to decode_frame() */
    unsigned long decoded;           /**< frames that produced an output line */
    unsigned long unknown_ids;       /**< frames with an identifier the database does not know */
    unsigned long short_frames;      /**< frames too short for their message */
    unsigned long malformed_lines;   /**< log lines that are not frames (decode_stream only) */
} decode_stats_t;

/**
 * Decode one frame.
 *
 * A known, complete frame produces exactly one line on @p out:
 *
 *     1764583200.105  BATTERY         voltage=48.00 V  current=-8.0 A  soc=45.0 %
 *
 * A bus always carries traffic the database does not describe (other vendors' nodes,
 * diagnostics, network management). Such frames are not an error: nothing is written,
 * `stats->unknown_ids` is incremented and DECODE_UNKNOWN_ID is returned. A frame that is
 * too short for its message writes nothing, increments `stats->short_frames` and returns
 * DECODE_SHORT.
 *
 * `stats->frames` counts every call.
 */
decode_result_t decode_frame(const can_frame_t *frame, FILE *out, decode_stats_t *stats);

/**
 * Decode a whole log: read lines from @p in until end of file and decode each frame.
 * Blank lines and lines starting with '#' are skipped silently; any other line that does
 * not parse is counted in `stats->malformed_lines`.
 *
 * @return 0 on success, -1 on a read error.
 */
int decode_stream(FILE *in, FILE *out, decode_stats_t *stats);

/** Print the totals, one per line, to @p out. */
void decode_print_stats(const decode_stats_t *stats, FILE *out);

#endif /* DECODE_H */
