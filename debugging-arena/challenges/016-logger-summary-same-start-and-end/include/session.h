/**
 * @file session.h
 * @brief Per-session statistics accumulated from a data-logger text log.
 *
 * Log grammar (one record per line, fields separated by commas):
 *
 *     # free text                 comment, ignored
 *     S,<name>                    a new session starts; name is 1..15 characters
 *     D,<epoch_s>,<temp_c100>     one sample: UTC epoch seconds, temperature in 0.01 degC
 *
 * Samples before the first `S` record belong to an implicit session called "(none)".
 */
#ifndef DLREPORT_SESSION_H
#define DLREPORT_SESSION_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define SESSION_NAME_MAX 16   /**< including the terminator */
#define SESSION_MAX      16   /**< sessions per log file */

/** Statistics of one session. Valid only when `samples > 0`. */
typedef struct {
    char     name[SESSION_NAME_MAX];
    uint32_t first_s;      /**< epoch of the first sample */
    uint32_t last_s;       /**< epoch of the last sample */
    uint32_t samples;
    int32_t  min_c100;
    int32_t  max_c100;
    int64_t  sum_c100;
} session_t;

typedef struct {
    session_t items[SESSION_MAX];
    size_t    count;
    unsigned  bad_lines;   /**< malformed or out-of-order records that were skipped */
} session_log_t;

/** Reset a log to "no sessions". */
void slog_init(session_log_t *log);

/**
 * @brief Feed one line (with or without the trailing newline).
 * @return 0 if the line was consumed, -1 if it was malformed (counted in bad_lines)
 */
int slog_feed_line(session_log_t *log, const char *line);

/**
 * @brief Read a whole stream line by line.
 * @return number of lines read
 */
unsigned slog_load(session_log_t *log, FILE *fp);

/** Mean temperature in 0.01 degC, rounded to nearest; 0 for an empty session. */
int32_t session_mean_c100(const session_t *s);

#endif /* DLREPORT_SESSION_H */
