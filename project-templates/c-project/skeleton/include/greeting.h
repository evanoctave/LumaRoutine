/**
 * @file greeting.h
 * @brief Builds the greeting text that the program prints.
 */
#ifndef GREETING_H
#define GREETING_H

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Write "Hello, <name>!" into a caller-supplied buffer.
 *
 * The result is NUL-terminated whenever @p out is non-NULL and @p out_size is non-zero,
 * even if it had to be truncated.
 *
 * @param[out] out      destination buffer
 * @param[in]  out_size size of @p out in bytes, including the terminator
 * @param[in]  name     who to greet; NULL or "" means "world"
 * @return true if the whole greeting fits; false if it was truncated or there is no buffer.
 */
bool greeting_format(char *out, size_t out_size, const char *name);

#endif /* GREETING_H */
