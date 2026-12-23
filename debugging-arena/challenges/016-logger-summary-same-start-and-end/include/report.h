/**
 * @file report.h
 * @brief The session summary table printed by dlreport.
 *
 * One line per session, columns separated by two spaces:
 *
 *     name (left, 15)  start HH:MM:SS  end HH:MM:SS  span HHH:MM:SS  samples (right, 7)
 *     min (right, 8)  max (right, 8)  mean (right, 8)       temperatures in degC, 2 decimals
 *
 * Example:
 *
 *     soak-60          08:15:02  08:47:40  000:32:38     1959     24.81     61.07     58.92
 */
#ifndef DLREPORT_REPORT_H
#define DLREPORT_REPORT_H

#include <stddef.h>
#include <stdio.h>

#include "session.h"

/**
 * @brief Write the column header (no trailing newline) into `out`.
 * @return number of characters written, or -1 if `cap` is too small
 */
int report_header(char *out, size_t cap);

/**
 * @brief Write the summary line of one session (no trailing newline) into `out`.
 * @return number of characters written, or -1 if `cap` is too small or the session is empty
 */
int report_session_line(const session_t *s, char *out, size_t cap);

/**
 * @brief Print header, one line per non-empty session and a footer to `fp`.
 * @return number of session lines printed
 */
unsigned report_write(const session_log_t *log, FILE *fp);

#endif /* DLREPORT_REPORT_H */
