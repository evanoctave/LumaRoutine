/**
 * @file status.h
 * @brief One status-code vocabulary shared by every eos library.
 *
 * Every fallible function in the eos libraries returns ::eos_status_t (or a count where a
 * negative value is impossible and the header says so). Zero is success, so the usual C idiom
 * works:
 *
 * @code
 *     eos_status_t st = eos_ringbuf_put(&rb, byte);
 *     if (st != EOS_OK) { ... }
 * @endcode
 *
 * Codes are negative so that functions which also need to return a length can use a signed
 * return type and keep the two apart (length >= 0, error < 0).
 *
 * Freestanding-safe: no libc dependency beyond the headers a freestanding implementation
 * provides. No dynamic allocation.
 */
#ifndef EOS_STATUS_H
#define EOS_STATUS_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * X-macro: the single place where status codes are defined.
 * X(name, value, human-readable text)
 */
#define EOS_STATUS_TABLE(X)                                                        \
    X(EOS_OK,              0,   "ok")                                              \
    X(EOS_ERR_ARG,        -1,   "invalid argument")                                \
    X(EOS_ERR_STATE,      -2,   "operation not valid in the current state")        \
    X(EOS_ERR_FULL,       -3,   "container or buffer is full")                     \
    X(EOS_ERR_EMPTY,      -4,   "container or buffer is empty")                    \
    X(EOS_ERR_NOMEM,      -5,   "out of memory / no free block")                   \
    X(EOS_ERR_OVERFLOW,   -6,   "value or length does not fit")                    \
    X(EOS_ERR_TIMEOUT,    -7,   "operation timed out")                             \
    X(EOS_ERR_BUSY,       -8,   "resource busy, try again")                        \
    X(EOS_ERR_IO,         -9,   "input/output error")                              \
    X(EOS_ERR_CRC,        -10,  "checksum or CRC mismatch")                        \
    X(EOS_ERR_FORMAT,     -11,  "malformed input")                                 \
    X(EOS_ERR_NOT_FOUND,  -12,  "item not found")                                  \
    X(EOS_ERR_EXISTS,     -13,  "item already exists")                             \
    X(EOS_ERR_UNSUPPORTED,-14,  "operation not supported")                         \
    X(EOS_ERR_RANGE,      -15,  "value out of range")                              \
    X(EOS_ERR_CLOSED,     -16,  "connection or channel closed")                    \
    X(EOS_ERR_AGAIN,      -17,  "no data available now (non-blocking)")            \
    X(EOS_ERR_INTERNAL,   -18,  "internal invariant violated")

/** Status codes. `EOS_OK` is 0; every error is negative. */
typedef enum eos_status {
#define EOS_STATUS_ENUM(name, value, text) name = (value),
    EOS_STATUS_TABLE(EOS_STATUS_ENUM)
#undef EOS_STATUS_ENUM
} eos_status_t;

/**
 * @brief Human-readable text for a status code.
 * @param st any value, including values that are not valid codes.
 * @return pointer to a static string; never NULL. Unknown values yield "unknown status".
 */
const char *eos_status_str(eos_status_t st);

/**
 * @brief Symbolic name of a status code ("EOS_ERR_FULL").
 * @return pointer to a static string; never NULL. Unknown values yield "EOS_?".
 */
const char *eos_status_name(eos_status_t st);

#ifdef __cplusplus
}
#endif

#endif /* EOS_STATUS_H */
