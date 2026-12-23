/**
 * @file board.h
 * @brief Everything that depends on the board. Porting means rewriting board_*.c.
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>

/** Exit statuses reported to the host by board_exit(). The emulator test checks them. */
enum board_exit_status {
    BOARD_EXIT_OK = 0,
    BOARD_EXIT_PANIC = 1,
    BOARD_EXIT_MALLOC_FAILED = 2,
    BOARD_EXIT_STACK_OVERFLOW = 3,
    BOARD_EXIT_ASSERT = 4,
};

/** Set up the console. Call once, before any other board function. */
void board_init(void);

/** Write a NUL-terminated string, busy-waiting. Not thread safe: one writer at a time. */
void board_write(const char *text);

/** Write an unsigned number in decimal. Same restrictions as board_write(). */
void board_write_u32(uint32_t value);

/** Stop the program and hand @p status to the host (QEMU exits with it). Never returns. */
_Noreturn void board_exit(enum board_exit_status status);

/** Mask interrupts, report @p reason and exit with BOARD_EXIT_PANIC. Never returns. */
_Noreturn void board_panic(const char *reason);

#endif /* BOARD_H */
