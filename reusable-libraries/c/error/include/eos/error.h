/**
 * @file error.h
 * @brief Error-handling toolkit on top of eos/status.h: early-return macros, a caller-owned
 *        error trace, assertions with a replaceable handler, and precondition macros.
 *
 * The header has four independent parts; use any of them alone.
 *
 * 1. **Control-flow macros** - ::EOS_TRY, ::EOS_CHECK and their `_GOTO` forms remove the
 *    repetitive `if (st != EOS_OK) return st;` without hiding anything else.
 * 2. **Error trace** - ::eos_error_trace_t remembers the last N places an error was noted
 *    (status, file, line, one context value) in storage the caller provides. ::EOS_ERROR_NOTE
 *    records and passes the status on, so it composes with the macros of part 1.
 * 3. **Assertions** - ::EOS_ASSERT, ::EOS_PRECONDITION and ::EOS_PANIC call
 *    eos_error_assert_failed(), which the application may replace at link time.
 * 4. **Argument checks** - ::EOS_REQUIRE and friends implement the eos rule "invalid arguments
 *    return EOS_ERR_ARG, they never crash".
 *
 * Naming: the statement macros are deliberately short (`EOS_TRY`, not `EOS_ERROR_TRY`) because
 * they appear on almost every line that uses them; all functions and types carry the usual
 * `eos_error_` prefix.
 *
 * Compile-time options (define on the compiler command line):
 *
 * | Macro                     | Default           | Effect                                         |
 * |---------------------------|-------------------|------------------------------------------------|
 * | `EOS_ERROR_FILE`          | `__FILE__`        | expression used as the file name in records and assertions (for example `__FILE_NAME__` on compilers that have it) |
 * | `EOS_ERROR_ASSERT_ENABLE` | 1                 | 0 compiles ::EOS_ASSERT and ::EOS_PRECONDITION out (::EOS_PANIC stays) |
 * | `EOS_ERROR_ASSERT_TEXT`   | 1                 | 0 passes "" instead of the expression text, saving one string per assertion |
 * | `EOS_ERROR_HOSTED`        | `__STDC_HOSTED__` | read only by src/error_assert.c: 1 = default handler prints to stderr and calls abort(), 0 = it loops forever |
 *
 * The trace, formatting and macros need nothing beyond `<stddef.h>`, `<stdint.h>` and
 * `<stdbool.h>`: no stdio, no dynamic allocation. Only the hosted default assertion handler uses
 * `<stdio.h>` and `<stdlib.h>`.
 */
#ifndef EOS_ERROR_H
#define EOS_ERROR_H

#include <stddef.h>
#include <stdint.h>

#include "eos/compiler.h"
#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- configuration ---------------------------------------------------------------------- */

/** File-name expression stored in error records and passed to the assertion handler. */
#ifndef EOS_ERROR_FILE
#define EOS_ERROR_FILE __FILE__
#endif

/** 1: ::EOS_ASSERT and ::EOS_PRECONDITION are checked. 0: they evaluate nothing. */
#ifndef EOS_ERROR_ASSERT_ENABLE
#define EOS_ERROR_ASSERT_ENABLE 1
#endif

/** 1: the failed expression's text is passed to the handler. 0: "" is passed instead. */
#ifndef EOS_ERROR_ASSERT_TEXT
#define EOS_ERROR_ASSERT_TEXT 1
#endif

/** Marks a function that never returns: `_Noreturn` in C11, `[[noreturn]]` in C++. */
#ifdef __cplusplus
#define EOS_ERROR_NORETURN [[noreturn]]
#else
#define EOS_ERROR_NORETURN _Noreturn
#endif

/* ======================================================================================== */
/* 1. Control-flow macros                                                                    */
/* ======================================================================================== */

/**
 * Evaluate `expr` (an ::eos_status_t) exactly once; if it is not `EOS_OK`, return it from the
 * enclosing function. The enclosing function must return ::eos_status_t.
 *
 * @code
 *     EOS_TRY(sensor_power_on(dev));      // if (st != EOS_OK) return st;
 *     EOS_TRY(sensor_read_id(dev, &id));
 * @endcode
 *
 * Only for functions that hold no resource at that point - with something to release, use
 * ::EOS_TRY_GOTO so the release code runs.
 */
#define EOS_TRY(expr)                                 \
    do {                                              \
        eos_status_t eos_try_status_ = (expr);        \
        if (eos_try_status_ != EOS_OK) {              \
            return eos_try_status_;                   \
        }                                             \
    } while (0)

/**
 * If `cond` is false, return `status` from the enclosing function. `status` is evaluated only
 * when the check fails, so it may be an ::EOS_ERROR_NOTE expression.
 *
 * @code
 *     EOS_CHECK(len <= sizeof frame->payload, EOS_ERR_OVERFLOW);
 * @endcode
 */
#define EOS_CHECK(cond, status)                       \
    do {                                              \
        if (!(cond)) {                                \
            return (status);                          \
        }                                             \
    } while (0)

/**
 * Goto-cleanup form of ::EOS_TRY: assign `expr` to the status variable `st`; if it is not
 * `EOS_OK`, jump to `label`. See the README for the full pattern.
 */
#define EOS_TRY_GOTO(st, expr, label)                 \
    do {                                              \
        (st) = (expr);                                \
        if ((st) != EOS_OK) {                         \
            goto label;                               \
        }                                             \
    } while (0)

/**
 * Goto-cleanup form of ::EOS_CHECK: if `cond` is false, assign `status` to the status variable
 * `st` and jump to `label`.
 */
#define EOS_CHECK_GOTO(st, cond, status, label)       \
    do {                                              \
        if (!(cond)) {                                \
            (st) = (status);                          \
            goto label;                               \
        }                                             \
    } while (0)

/* ======================================================================================== */
/* 2. Error records and the error trace                                                      */
/* ======================================================================================== */

/** One noted error: what went wrong, where, and one number of context. */
typedef struct eos_error_record {
    const char *file;    /**< file name as given (a string literal: stored, not copied); may be NULL */
    eos_status_t status; /**< the status code */
    uint32_t line;       /**< source line */
    uint32_t context;    /**< caller-chosen detail: an index, a device address, a raw error code... */
} eos_error_record_t;

/**
 * Ring of the most recent error records, in storage owned by the caller. When it is full the
 * oldest record is overwritten; `total` keeps counting, so "how many errors were there, and how
 * many did I lose" is always answerable. Treat the members as private.
 *
 * Not thread-safe: one trace belongs to one execution context (one task, or the main loop, or
 * one interrupt priority), or the caller serializes access.
 */
typedef struct eos_error_trace {
    eos_error_record_t *records; /**< caller storage, `capacity` elements */
    size_t capacity;             /**< number of elements in `records` (> 0) */
    size_t next;                 /**< index the next record is written to */
    size_t count;                /**< records currently retained (<= capacity) */
    uint32_t total;              /**< records ever pushed; saturates at UINT32_MAX */
} eos_error_trace_t;

/**
 * @brief Prepare an empty trace over caller-supplied storage.
 * @param trace    trace object to initialize.
 * @param storage  array of `capacity` records; must outlive the trace.
 * @param capacity number of records to keep (> 0). Each costs `sizeof(eos_error_record_t)`.
 * @retval EOS_OK      ready.
 * @retval EOS_ERR_ARG `trace` or `storage` is NULL, or `capacity` is 0.
 *
 * O(1): the storage is not cleared. Does not block. Any context.
 */
EOS_NODISCARD eos_status_t eos_error_trace_init(eos_error_trace_t *trace,
                                                eos_error_record_t *storage, size_t capacity);

/**
 * @brief Append a record, overwriting the oldest one when the trace is full.
 * @param trace   an initialized trace.
 * @param status  status code to store (any value; `EOS_OK` is stored too).
 * @param file    file name, stored as a pointer: pass a string with static lifetime. May be NULL.
 * @param line    source line.
 * @param context caller-chosen detail value.
 * @retval EOS_OK      stored.
 * @retval EOS_ERR_ARG `trace` is NULL or was never initialized.
 *
 * O(1), no loops. Does not block. Safe in an interrupt handler provided nothing else can touch
 * the same trace at the same time.
 */
eos_status_t eos_error_trace_push(eos_error_trace_t *trace, eos_status_t status, const char *file,
                                  uint32_t line, uint32_t context);

/**
 * @brief Record `status` if it is an error and hand it straight back. Normally called through
 *        ::EOS_ERROR_NOTE.
 *
 * `EOS_OK` is not recorded, and a NULL `trace` records nothing, so library code can accept an
 * optional trace without `if`s at every call site.
 *
 * @return `status`, unchanged, always.
 *
 * O(1). Does not block. Same context rule as eos_error_trace_push().
 */
eos_status_t eos_error_note(eos_error_trace_t *trace, eos_status_t status, const char *file,
                            uint32_t line, uint32_t context);

/**
 * Record `status` in `trace` with the current file and line, then yield `status`. An expression,
 * so it works wherever a status is expected:
 *
 * @code
 *     return EOS_ERROR_NOTE(trace, EOS_ERR_TIMEOUT, elapsed_ms);          // originate
 *     EOS_TRY(EOS_ERROR_NOTE(trace, bus_write(bus, addr, buf, n), addr)); // propagate + record
 *     EOS_CHECK(n <= 32u, EOS_ERROR_NOTE(trace, EOS_ERR_RANGE, n));       // validate + record
 * @endcode
 *
 * `status` is evaluated exactly once. `context` is converted to `uint32_t` (only the low 32 bits
 * of a wider value are kept). `trace` may be NULL. These are function arguments: `context` is
 * evaluated even when `status` is EOS_OK, and C does not say whether before or after `status`,
 * so it must not read something that the `status` expression writes.
 */
#define EOS_ERROR_NOTE(trace, status, context) \
    eos_error_note((trace), (status), EOS_ERROR_FILE, (uint32_t)__LINE__, (uint32_t)(context))

/** ::EOS_TRY that also records a failure in `trace` (which may be NULL) with a context value. */
#define EOS_TRY_CTX(trace, expr, context) EOS_TRY(EOS_ERROR_NOTE((trace), (expr), (context)))

/** ::EOS_CHECK that also records the failure in `trace` (which may be NULL) with a context value. */
#define EOS_CHECK_CTX(trace, cond, status, context) \
    EOS_CHECK((cond), EOS_ERROR_NOTE((trace), (status), (context)))

/** @brief Number of records currently retained (0 .. capacity); 0 for NULL. O(1). */
size_t eos_error_trace_count(const eos_error_trace_t *trace);

/**
 * @brief Number of records ever pushed since init or clear, including overwritten ones;
 *        saturates at UINT32_MAX; 0 for NULL. `total - count` records were lost. O(1).
 */
uint32_t eos_error_trace_total(const eos_error_trace_t *trace);

/**
 * @brief Copy one retained record, by age.
 * @param trace an initialized trace.
 * @param index 0 is the oldest retained record, `count - 1` the newest.
 * @param out   receives the record.
 * @retval EOS_OK        `*out` filled in.
 * @retval EOS_ERR_ARG   `trace` or `out` is NULL.
 * @retval EOS_ERR_RANGE `index >= eos_error_trace_count(trace)`.
 *
 * O(1). Does not block.
 */
EOS_NODISCARD eos_status_t eos_error_trace_get(const eos_error_trace_t *trace, size_t index,
                                               eos_error_record_t *out);

/**
 * @brief Copy the newest record.
 * @retval EOS_OK        `*out` filled in.
 * @retval EOS_ERR_ARG   `trace` or `out` is NULL.
 * @retval EOS_ERR_EMPTY nothing has been recorded.
 *
 * O(1). Does not block.
 */
EOS_NODISCARD eos_status_t eos_error_trace_latest(const eos_error_trace_t *trace,
                                                  eos_error_record_t *out);

/**
 * @brief Forget all records and set the total back to 0. The storage and capacity are kept.
 * @retval EOS_OK      cleared.
 * @retval EOS_ERR_ARG `trace` is NULL.
 *
 * O(1). Does not block.
 */
eos_status_t eos_error_trace_clear(eos_error_trace_t *trace);

/** Buffer size sufficient for eos_error_format() with a file name of up to 30 characters. */
#define EOS_ERROR_FORMAT_SIZE 80u

/**
 * @brief Render a record as one line of text, for example
 *        `EOS_ERR_TIMEOUT at sensor.c:57 ctx=0x00000048`.
 *
 * The status is printed by name (eos_status_name()), the file by its last path component, the
 * line in decimal and the context as eight hexadecimal digits. The output is always
 * NUL-terminated. Written without `printf`, so it is usable where stdio is not.
 *
 * @param record   record to render.
 * @param buf      destination.
 * @param buf_size size of `buf` in bytes (> 0); ::EOS_ERROR_FORMAT_SIZE bytes hold any record
 *                 whose file name is at most 30 characters long.
 * @retval EOS_OK           the whole text fits.
 * @retval EOS_ERR_ARG      `record` or `buf` is NULL, or `buf_size` is 0.
 * @retval EOS_ERR_OVERFLOW the text was cut to `buf_size - 1` characters.
 *
 * O(length of output + length of the file path). Does not block. Any context.
 */
EOS_NODISCARD eos_status_t eos_error_format(const eos_error_record_t *record, char *buf,
                                            size_t buf_size);

/**
 * @brief Last component of a path: the part after the final `/` or `\`.
 * @param path a NUL-terminated string, or NULL.
 * @return pointer into `path`; `"?"` when `path` is NULL. Never NULL.
 *
 * O(length). Useful because `__FILE__` is whatever path the build system passed to the
 * compiler, often a long absolute one.
 */
const char *eos_error_basename(const char *path);

/* ======================================================================================== */
/* 3. Assertions                                                                             */
/* ======================================================================================== */

/**
 * @brief Called when an assertion fails. Must not return.
 *
 * The library ships a default, defined as a *weak* symbol in its own source file
 * (src/error_assert.c):
 *
 * - hosted build (`EOS_ERROR_HOSTED` = 1, the default when `__STDC_HOSTED__` is 1): prints
 *   `<file>:<line>: assertion failed: <expr>` to stderr, flushes, and calls `abort()`;
 * - freestanding build (`EOS_ERROR_HOSTED` = 0, the default under `-ffreestanding`): loops
 *   forever. It does not disable interrupts, touch a watchdog or reset the processor, because
 *   the library does not know the hardware. On a real product, replace it.
 *
 * To replace it, define a function with exactly this name and signature anywhere in the
 * application; the linker then uses yours. A typical firmware handler disables interrupts, saves
 * `file`/`line` to memory that survives a reset, and requests a system reset - or, in a debug
 * build, hits a breakpoint instruction. Because the function is declared no-return, a
 * replacement that returns has undefined behaviour: reset, loop, or (in unit tests) `longjmp`.
 *
 * @param file file name as produced by `EOS_ERROR_FILE`.
 * @param line source line of the failed assertion.
 * @param expr text of the failed expression, the ::EOS_PANIC message, or "" when
 *             `EOS_ERROR_ASSERT_TEXT` is 0. Never NULL when called through the macros.
 */
EOS_ERROR_NORETURN void eos_error_assert_failed(const char *file, uint32_t line, const char *expr);

/** @cond private */
#if EOS_ERROR_ASSERT_TEXT
#define EOS_ERROR_TEXT_(text) text
#else
#define EOS_ERROR_TEXT_(text) ""
#endif
#define EOS_ERROR_FAIL_(text) \
    eos_error_assert_failed(EOS_ERROR_FILE, (uint32_t)__LINE__, EOS_ERROR_TEXT_(text))
/** @endcond */

/**
 * Stop the program: an unconditional call to eos_error_assert_failed() with a message. For
 * states that "cannot happen" (the default branch of a switch over an enum). Never compiled out.
 */
#define EOS_PANIC(message) EOS_ERROR_FAIL_(message)

#if EOS_ERROR_ASSERT_ENABLE
/**
 * Check an internal invariant: something that can only be false if *this* code has a bug.
 * `cond` is evaluated exactly once; if it is false the assertion handler is called. Do not put
 * side effects in `cond`: with `EOS_ERROR_ASSERT_ENABLE` = 0 it is not evaluated at all.
 * Never use an assertion for conditions the outside world can cause (bad input, a device that
 * does not answer): those are errors and get a status code.
 */
#define EOS_ASSERT(cond) ((cond) ? (void)0 : EOS_ERROR_FAIL_(#cond))

/**
 * Check a function's contract on entry: a condition the *caller* is obliged to guarantee. Same
 * mechanics as ::EOS_ASSERT; the handler receives `"precondition: <cond>"`, which tells the
 * reader of a crash report to look at the caller, not at this function. For internal functions;
 * a public API boundary uses ::EOS_REQUIRE instead.
 */
#define EOS_PRECONDITION(cond) ((cond) ? (void)0 : EOS_ERROR_FAIL_("precondition: " #cond))
#else
/* Disabled: the condition is type-checked (inside sizeof) but never evaluated, so variables used
 * only in assertions do not become "unused" and no code is generated. */
#define EOS_ASSERT(cond) ((void)sizeof((cond) ? 1 : 0))
#define EOS_PRECONDITION(cond) ((void)sizeof((cond) ? 1 : 0))
#endif

/* ======================================================================================== */
/* 4. Argument checks at a public API boundary                                               */
/* ======================================================================================== */

/**
 * Return `EOS_ERR_ARG` from the enclosing function unless `cond` holds. This is the eos rule for
 * public functions: a wrong argument is reported, it never crashes. Always active.
 *
 * @code
 *     eos_status_t eos_thing_write(eos_thing_t *t, const uint8_t *data, size_t len)
 *     {
 *         EOS_REQUIRE_NOT_NULL(t);
 *         EOS_REQUIRE((data != NULL) || (len == 0u));
 *         ...
 * @endcode
 */
#define EOS_REQUIRE(cond) EOS_CHECK((cond), EOS_ERR_ARG)

/** ::EOS_REQUIRE for the most common case: return `EOS_ERR_ARG` if `ptr` is NULL. */
#define EOS_REQUIRE_NOT_NULL(ptr) EOS_CHECK((ptr) != NULL, EOS_ERR_ARG)

/**
 * For functions that do not return ::eos_status_t: return `value` unless `cond` holds.
 *
 * @code
 *     size_t eos_thing_count(const eos_thing_t *t)
 *     {
 *         EOS_REQUIRE_OR_RETURN(t != NULL, 0u);
 *         return t->count;
 *     }
 * @endcode
 */
#define EOS_REQUIRE_OR_RETURN(cond, value)            \
    do {                                              \
        if (!(cond)) {                                \
            return (value);                           \
        }                                             \
    } while (0)

#ifdef __cplusplus
}
#endif

#endif /* EOS_ERROR_H */
