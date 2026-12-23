/** @file What the application may ask of the board. No register or pin names appear here. */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

/** LED, console at 115200 8N1 and a 1 ms tick. */
void board_init(void);
/** Milliseconds since board_init(); wraps after about 49.7 days. */
uint32_t board_millis(void);
void board_led_set(bool on);
/** Blocking; "\n" is sent as "\r\n". */
void board_console_write(const char *s);
/** Sleep until the next interrupt. */
void board_idle(void);
#ifdef QEMU_SMOKE
/** End the emulator run with @p code. */
void board_exit(int code);
#endif

#endif
