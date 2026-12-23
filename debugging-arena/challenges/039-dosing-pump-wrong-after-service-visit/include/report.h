/**
 * @file report.h
 * @brief The field-service report (command 'R' on the service port).
 *
 * The service laptop parses the report; its format is fixed. The last line carries the
 * CRC-16/CCITT-FALSE of every byte that precedes that line.
 */
#ifndef DOSER_REPORT_H
#define DOSER_REPORT_H

#include <stdint.h>

#define REPORT_EVENTS 16u   /**< newest events listed in the report */

/** Format the report and send it to the service port. */
void report_send(uint32_t time_s);

#endif /* DOSER_REPORT_H */
