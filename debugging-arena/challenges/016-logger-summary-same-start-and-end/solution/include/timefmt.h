/**
 * @file timefmt.h
 * @brief Text formatting of times for the dlreport tool.
 *
 * The logger stores every sample with a UTC epoch timestamp (seconds). Reports show
 * the time of day and spans, never dates: one log file covers one bench day.
 */
#ifndef DLREPORT_TIMEFMT_H
#define DLREPORT_TIMEFMT_H

#include <stdint.h>

/** Number of characters in "HH:MM:SS" plus the terminator. */
#define TF_CLOCK_LEN 9

/** Number of characters in "HHH:MM:SS" plus the terminator. */
#define TF_SPAN_LEN 10

/**
 * @brief Format the time of day of an epoch timestamp as "HH:MM:SS" (UTC).
 * @param epoch_s seconds since 1970-01-01T00:00:00Z
 * @param out     caller-owned buffer that receives the text; the result is valid for as long
 *                as the caller keeps the buffer, independent of any other call
 * @return `out`
 */
const char *tf_clock(uint32_t epoch_s, char out[TF_CLOCK_LEN]);

/**
 * @brief Format a span as "HHH:MM:SS"; hours are not wrapped at 24 and saturate at 999:59:59.
 * @param seconds length of the span
 * @param out     caller-owned buffer that receives the text
 * @return `out`
 */
const char *tf_span(uint32_t seconds, char out[TF_SPAN_LEN]);

/**
 * @brief Parse "HH:MM:SS" into seconds since midnight.
 * @return 0 on success, -1 if the text is not a valid time of day
 */
int tf_parse_clock(const char *text, uint32_t *seconds_out);

#endif /* DLREPORT_TIMEFMT_H */
