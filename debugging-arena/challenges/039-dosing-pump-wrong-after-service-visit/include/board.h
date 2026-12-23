/**
 * @file board.h
 * @brief The little that the application needs from the board.
 */
#ifndef DOSER_BOARD_H
#define DOSER_BOARD_H

#include <stddef.h>

/** Set up the service port (USART2). */
void board_init(void);

/** Send @p n bytes to the service port; returns when they have been handed to the UART. */
void board_write(const char *data, size_t n);

#endif /* DOSER_BOARD_H */
