/** @file Number formatting without a C library. Hardware independent, tested on the host. */
#ifndef FORMAT_H
#define FORMAT_H

#include <stddef.h>
#include <stdint.h>

/**
 * Write @p value in decimal, NUL-terminated, into @p buf.
 * @return number of digits written, or 0 if @p buf_size is too small for the digits and the
 *         terminator (then @p buf holds an empty string, unless @p buf_size is 0).
 */
size_t format_u32(uint32_t value, char *buf, size_t buf_size);

#endif
