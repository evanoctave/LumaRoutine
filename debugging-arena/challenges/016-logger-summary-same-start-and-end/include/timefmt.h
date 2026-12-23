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

/**
 * @brief Format the time of day of an epoch timestamp as "HH:MM:SS" (UTC).
 * @param epoch_s seconds since 1970-01-01T00:00:00Z
 * @return NUL-terminated text, exactly 8 characters long
 */
const char *tf_clock(uint32_t epoch_s);

/**
 * @brief Format a span as "HHH:MM:SS"; hours are not wrapped at 24.
 * @param seconds length of the span
 * @return NUL-terminated text, 9 characters long for spans below 1000 h
 */
const char *tf_span(uint32_t seconds);

/**
 * @brief Parse "HH:MM:SS" into seconds since midnight.
 * @return 0 on success, -1 if the text is not a valid time of day
 */
int tf_parse_clock(const char *text, uint32_t *seconds_out);

#endif /* DLREPORT_TIMEFMT_H */
