/**
 * @file cmdparse.h
 * @brief Command interpreter core for serial consoles and test shells.
 *
 * Three layers, each usable on its own:
 *  1. eos_cmdparse_tokenize() splits a line into an argv array, in place.
 *  2. eos_cmdparse_execute() looks the first word up in a const command table and calls it.
 *  3. eos_cmdparse_feed() builds lines one received character at a time.
 *
 * All output goes through a caller-supplied write function, so the same code drives a UART, a
 * socket or stdout. Lines written by this library end in "\r\n".
 *
 * Freestanding-safe: needs `<string.h>` (strcmp, strlen) and eos_common. No dynamic allocation,
 * no global state, no stdio. Not thread-safe: use each instance from one context at a time.
 */
#ifndef EOS_CMDPARSE_H
#define EOS_CMDPARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Most words in a command line, counting the command name. Sizes an array on the stack. */
#ifndef EOS_CMDPARSE_MAX_ARGS
#define EOS_CMDPARSE_MAX_ARGS 16
#endif

#if (EOS_CMDPARSE_MAX_ARGS < 2) || (EOS_CMDPARSE_MAX_ARGS > 255)
#error "EOS_CMDPARSE_MAX_ARGS must be in 2..255"
#endif

/** A console instance. Defined below; callers allocate it but use it only through the API. */
typedef struct eos_cmdparse eos_cmdparse_t;

/**
 * Output function: send `len` bytes of `text` (not NUL-terminated by contract). `len` is never
 * zero. It may block; a UART implementation typically copies into a transmit buffer.
 */
typedef void (*eos_cmdparse_write_fn)(void *ctx, const char *text, size_t len);

/**
 * Command handler. `argv[0]` is the command name and `argc` includes it, as in main(). The
 * strings point into the line buffer and are valid only until the handler returns. The argument
 * count has already been checked against the table.
 *
 * Return ::EOS_OK on success. Any other status is printed as "error: <name>: <text>" and
 * returned to whoever ran the line.
 */
typedef eos_status_t (*eos_cmdparse_handler_fn)(eos_cmdparse_t *cli, size_t argc,
                                                char *const argv[]);

/** One command. Declare the table `static const` so it stays in flash. */
typedef struct eos_cmdparse_cmd {
    const char *name;                /**< Word that selects the command; not empty. */
    const char *help;                /**< One line shown by `help`; may be NULL. */
    eos_cmdparse_handler_fn handler; /**< Required. */
    uint8_t min_args;                /**< Fewest arguments, not counting the name. */
    uint8_t max_args;                /**< Most; below ::EOS_CMDPARSE_MAX_ARGS. */
} eos_cmdparse_cmd_t;

/** Instance storage. Treat the fields as private. */
struct eos_cmdparse {
    const eos_cmdparse_cmd_t *cmds; /**< Command table; NULL until initialized. */
    size_t num_cmds;                /**< Rows in the table. */
    eos_cmdparse_write_fn write;    /**< Output function. */
    void *ctx;                      /**< Caller context. */
    const char *prompt;             /**< Printed after each line; NULL for none. */
    char *line;                     /**< Caller's line buffer. */
    size_t line_size;               /**< Its size, including room for the NUL. */
    size_t len;                     /**< Characters accumulated. */
    bool echo;                      /**< Echo typed characters. */
    bool overflow;                  /**< The current line did not fit. */
    bool last_cr;                   /**< Previous byte was CR (to swallow the LF of CRLF). */
    bool busy;                      /**< A line from eos_cmdparse_feed() is executing. */
};

/**
 * @brief Split a line into words, modifying it in place.
 *
 * Words are separated by spaces, tabs, CR or LF. A double-quoted section may contain
 * separators and joins with adjacent text (`a"b c"d` is the one word `ab cd`); `""` is an empty
 * word. A backslash, inside or outside quotes, makes the next character literal, except that
 * `\n`, `\r` and `\t` become newline, carriage return and tab.
 *
 * @param line      NUL-terminated, writable. Rewritten: do not rely on its contents afterwards.
 * @param argv      receives pointers into `line`.
 * @param argv_cap  number of elements in `argv`.
 * @param argc      receives the number of words; 0 on any error.
 * @retval EOS_OK            split (possibly into zero words).
 * @retval EOS_ERR_ARG       a pointer is NULL.
 * @retval EOS_ERR_FORMAT    unterminated quote, or a backslash at the end of the line.
 * @retval EOS_ERR_OVERFLOW  more than `argv_cap` words.
 *
 * O(length). Does not block. Reentrant: safe anywhere the buffers are not shared.
 */
eos_status_t eos_cmdparse_tokenize(char *line, char *argv[], size_t argv_cap, size_t *argc);

/**
 * @brief Initialize a console. Echo is off and there is no prompt.
 *
 * @param cli        instance storage.
 * @param cmds       table of `num_cmds` commands; must outlive the instance.
 * @param num_cmds   at least 1.
 * @param line_buf   storage for one line, used only by eos_cmdparse_feed().
 * @param line_size  at least 2; the longest line accepted is `line_size - 1` characters.
 * @param write      output function.
 * @param ctx        passed to `write` and returned by eos_cmdparse_context(); may be NULL.
 * @retval EOS_OK          ready.
 * @retval EOS_ERR_ARG     a required pointer is NULL, a size is too small, or a row has no
 *                         name, no handler, `min_args > max_args` or `max_args` too large.
 * @retval EOS_ERR_EXISTS  two rows have the same name.
 *
 * On error the instance is unusable (later calls report ::EOS_ERR_STATE).
 * O(num_cmds^2) for the duplicate check. Does not block.
 */
eos_status_t eos_cmdparse_init(eos_cmdparse_t *cli, const eos_cmdparse_cmd_t *cmds,
                               size_t num_cmds, char *line_buf, size_t line_size,
                               eos_cmdparse_write_fn write, void *ctx);

/**
 * @brief Turn echo on for a raw serial terminal, off when the other end echoes by itself.
 * @return ::EOS_OK, ::EOS_ERR_ARG (NULL) or ::EOS_ERR_STATE. O(1).
 */
eos_status_t eos_cmdparse_set_echo(eos_cmdparse_t *cli, bool echo);

/**
 * @brief Set the prompt (NULL for none) and, if not NULL, write it immediately. The string must
 *        outlive the instance.
 * @return ::EOS_OK, ::EOS_ERR_ARG (NULL `cli`) or ::EOS_ERR_STATE. Blocks if `write` blocks.
 */
eos_status_t eos_cmdparse_set_prompt(eos_cmdparse_t *cli, const char *prompt);

/**
 * @brief Run one complete line: tokenize, look up, check the argument count, call the handler.
 *
 * The name `help` is built in (`help` lists everything, `help <name>` shows one command) unless
 * the table defines its own. Every failure also writes a message.
 *
 * @param cli   initialized instance.
 * @param line  writable NUL-terminated line; modified.
 * @retval EOS_OK             ran and the handler succeeded, or the line was blank.
 * @retval EOS_ERR_ARG        `cli` or `line` is NULL.
 * @retval EOS_ERR_STATE      not initialized.
 * @retval EOS_ERR_FORMAT     bad quoting.
 * @retval EOS_ERR_OVERFLOW   more than ::EOS_CMDPARSE_MAX_ARGS words.
 * @retval EOS_ERR_NOT_FOUND  unknown command.
 * @retval EOS_ERR_RANGE      wrong number of arguments.
 * @return otherwise whatever the handler returned (which may also be one of the above).
 *
 * O(length + num_cmds) plus the handler. Blocks if `write` or the handler blocks, so call it
 * from the main loop or a task, not from an interrupt handler.
 */
eos_status_t eos_cmdparse_execute(eos_cmdparse_t *cli, char *line);

/**
 * @brief Give the console one received character.
 *
 * CR, LF and CRLF each end a line. Backspace (0x08) and DEL (0x7F) erase one byte. Ctrl-C
 * (0x03) abandons the line. Other control characters, tab excepted, are ignored. A line that
 * does not fit is discarded whole when its terminator arrives - never truncated and executed.
 *
 * @retval EOS_OK            character consumed, or a line ran successfully.
 * @retval EOS_ERR_OVERFLOW  a too-long line ended and was discarded (or the line had too many
 *                           words).
 * @retval EOS_ERR_ARG       `cli` is NULL.
 * @retval EOS_ERR_STATE     not initialized.
 * @retval EOS_ERR_BUSY      called while a line from this function is still executing.
 * @return for a completed line, the result of eos_cmdparse_execute().
 *
 * O(1) until a terminator arrives, which executes the line: same context rule as
 * eos_cmdparse_execute(). In an interrupt handler, only queue the byte.
 */
eos_status_t eos_cmdparse_feed(eos_cmdparse_t *cli, char c);

/** @brief The `ctx` given to init (NULL if `cli` is NULL). O(1). */
void *eos_cmdparse_context(const eos_cmdparse_t *cli);

/** @brief Write a string. Does nothing if an argument is NULL or `cli` is uninitialized. */
void eos_cmdparse_puts(eos_cmdparse_t *cli, const char *text);

/** @brief Write an unsigned integer in decimal. */
void eos_cmdparse_put_u32(eos_cmdparse_t *cli, uint32_t value);

/** @brief Write a signed integer in decimal. */
void eos_cmdparse_put_i32(eos_cmdparse_t *cli, int32_t value);

/**
 * @brief Parse an unsigned integer and check it lies in [`min`, `max`].
 *
 * Accepts an optional `+`, then decimal digits, `0x` hex or `0b` binary (prefix letters in
 * either case). A leading zero does NOT mean octal. No surrounding spaces.
 *
 * @retval EOS_OK          `*out` written.
 * @retval EOS_ERR_ARG     NULL pointer or `min > max`.
 * @retval EOS_ERR_FORMAT  not a number (including a `-` sign).
 * @retval EOS_ERR_RANGE   a number, but outside the range or above UINT32_MAX.
 *
 * `*out` is untouched on error. O(length). Reentrant.
 */
eos_status_t eos_cmdparse_parse_u32(const char *text, uint32_t min, uint32_t max, uint32_t *out);

/** @brief As eos_cmdparse_parse_u32(), signed: an optional `+` or `-` precedes the digits. */
eos_status_t eos_cmdparse_parse_i32(const char *text, int32_t min, int32_t max, int32_t *out);

/**
 * @brief Parse a string of hex digit pairs ("deadBEEF", optionally prefixed `0x`) into bytes,
 *        first pair first.
 *
 * @retval EOS_OK            `*len` bytes written to `buf`.
 * @retval EOS_ERR_ARG       NULL pointer.
 * @retval EOS_ERR_FORMAT    empty, odd number of digits, or a non-hex character.
 * @retval EOS_ERR_OVERFLOW  more than `cap` bytes.
 *
 * Nothing is written on error. O(length). Reentrant.
 */
eos_status_t eos_cmdparse_parse_hex(const char *text, uint8_t *buf, size_t cap, size_t *len);

/**
 * @brief Parse "on"/"true" or "off"/"false", ignoring ASCII case.
 * @return ::EOS_OK, ::EOS_ERR_ARG (NULL) or ::EOS_ERR_FORMAT. `*out` untouched on error.
 */
eos_status_t eos_cmdparse_parse_bool(const char *text, bool *out);

#ifdef __cplusplus
}
#endif

#endif /* EOS_CMDPARSE_H */
