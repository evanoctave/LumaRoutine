/**
 * @file log.h
 * @brief Leveled logging for firmware and host tools, with no heap and bounded work per call.
 *
 * A log call travels through three filters, cheapest first:
 *
 *  1. **Compile time.** `EOS_LOG_COMPILE_LEVEL` removes every `EOS_LOG_<LEVEL>(...)` call below
 *     it from the program: no code, no format string in flash, arguments not evaluated.
 *  2. **Run time, per logger.** A global threshold, overridden per module tag
 *     (::eos_log_set_level, ::eos_log_set_module_level). A record that fails here costs one
 *     short critical section and a few comparisons; nothing is formatted.
 *  3. **Run time, per sink.** Each registered sink (output) has its own minimum level, so a UART
 *     can show INFO and above while a RAM trace keeps DEBUG.
 *
 * Records that pass are formatted with `vsnprintf` into a fixed-size record
 * (::eos_log_record_t, `EOS_LOG_MSG_MAX` bytes of text; longer messages are cut and visibly
 * marked) and then either
 *
 *  - **immediate mode** (default): handed to the sinks before the call returns, or
 *  - **deferred mode** (::eos_log_set_deferred): stored in a caller-supplied ring of records and
 *    handed to the sinks later by ::eos_log_flush, called from the main loop. The logging call
 *    then never runs a sink, which is what makes it usable from an interrupt handler.
 *
 * Requirements: a C library with `vsnprintf`, `memcpy`, `memset`, `strlen`, `strcmp`. No dynamic
 * allocation. One global object exists: the default logger behind ::eos_log_default.
 *
 * ### Build-time configuration
 *
 * | Macro | Default | Meaning |
 * |---|---|---|
 * | `EOS_LOG_COMPILE_LEVEL` | `EOS_LOG_LEVEL_TRACE` | Calls below this level are removed. May differ per source file. |
 * | `EOS_LOG_WITH_LOCATION` | 1 | 1: records carry `__FILE__`/`__LINE__`. 0: they do not, and no file-name strings reach the binary. May differ per source file. |
 * | `EOS_LOG_MSG_MAX` | 128 | Bytes of message text per record, including the terminating NUL. 48 to 65535. |
 * | `EOS_LOG_MAX_SINKS` | 4 | Sinks per logger. At least 1. |
 * | `EOS_LOG_MAX_MODULES` | 8 | Per-module level overrides per logger. At least 1. |
 *
 * The last three change the layout of ::eos_log_record_t and ::eos_log_t. They must have the
 * same value in the library and in every file that includes this header - set them once for the
 * whole build (for example `target_compile_definitions(eos_log PUBLIC EOS_LOG_MSG_MAX=64)`),
 * never with a `#define` in one source file.
 */
#ifndef EOS_LOG_H
#define EOS_LOG_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/compiler.h"
#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================================
 * Levels
 * ========================================================================================== */

/**
 * @name Severity levels, least to most severe.
 *
 * These are macros and not an `enum` for one reason: `EOS_LOG_COMPILE_LEVEL` is compared with
 * them in `#if`, and the preprocessor knows nothing about enumerations - inside `#if` every
 * identifier that is not a macro is replaced by 0 (C11 6.10.1 paragraph 4), so every comparison
 * against an enum constant would silently be a comparison against 0.
 * @{
 */
#define EOS_LOG_LEVEL_TRACE 0 /**< step-by-step detail, normally compiled out */
#define EOS_LOG_LEVEL_DEBUG 1 /**< information for the developer */
#define EOS_LOG_LEVEL_INFO  2 /**< normal, noteworthy events */
#define EOS_LOG_LEVEL_WARN  3 /**< unexpected, but handled */
#define EOS_LOG_LEVEL_ERROR 4 /**< an operation failed */
#define EOS_LOG_LEVEL_FATAL 5 /**< the system cannot continue */
#define EOS_LOG_LEVEL_OFF   6 /**< as a threshold: nothing passes. Not a level a record can have. */
/** @} */

/** A level or threshold: one of the `EOS_LOG_LEVEL_*` values. */
typedef uint8_t eos_log_level_t;

/* ============================================================================================
 * Build-time configuration (see the table at the top of this file)
 * ========================================================================================== */

#ifndef EOS_LOG_COMPILE_LEVEL
#define EOS_LOG_COMPILE_LEVEL EOS_LOG_LEVEL_TRACE
#endif

#ifndef EOS_LOG_WITH_LOCATION
#define EOS_LOG_WITH_LOCATION 1
#endif

#ifndef EOS_LOG_MSG_MAX
#define EOS_LOG_MSG_MAX 128
#endif

#ifndef EOS_LOG_MAX_SINKS
#define EOS_LOG_MAX_SINKS 4
#endif

#ifndef EOS_LOG_MAX_MODULES
#define EOS_LOG_MAX_MODULES 8
#endif

#if (EOS_LOG_MSG_MAX < 48) || (EOS_LOG_MSG_MAX > 65535)
#error "EOS_LOG_MSG_MAX must be between 48 and 65535"
#endif
#if (EOS_LOG_MAX_SINKS < 1) || (EOS_LOG_MAX_MODULES < 1)
#error "EOS_LOG_MAX_SINKS and EOS_LOG_MAX_MODULES must be at least 1"
#endif

/* ============================================================================================
 * Records, callbacks, the logger object
 * ========================================================================================== */

/** ::eos_log_record_t flag: the message did not fit and ends in "..." instead of its real end. */
#define EOS_LOG_FLAG_TRUNCATED 0x01u

/**
 * One formatted log record: what a sink receives. 20 + `EOS_LOG_MSG_MAX` bytes on a 32-bit
 * target. The record a sink is given is valid only during the call; copy what you keep.
 */
typedef struct eos_log_record {
    uint32_t timestamp;         /**< value of the clock callback when the record was made; 0 without a clock */
    const char *tag;            /**< module tag; never NULL (may be "") */
    const char *file;           /**< source file, or NULL when not recorded */
    uint32_t line;              /**< source line, or 0 when not recorded */
    uint16_t len;               /**< strlen(msg) */
    eos_log_level_t level;      /**< EOS_LOG_LEVEL_TRACE .. EOS_LOG_LEVEL_FATAL */
    uint8_t flags;              /**< test with EOS_LOG_FLAG_TRUNCATED; other bits are internal */
    char msg[EOS_LOG_MSG_MAX];  /**< NUL-terminated message text, no trailing newline added */
} eos_log_record_t;

/**
 * @brief A sink: receives every record at or above its minimum level and outputs it somewhere.
 *
 * Immediate mode calls sinks from the logging call, in the logging context, **with the logger's
 * lock held**. Deferred mode calls them from ::eos_log_flush, **without the lock**. A sink may
 * block (that is the caller's choice of sink), must not keep the `rec` pointer, and must not log
 * to the logger that is calling it while that logger is in immediate mode.
 */
typedef void (*eos_log_sink_fn)(const eos_log_record_t *rec, void *ctx);

/**
 * @brief Timestamp source. The unit is the user's choice (milliseconds since boot is typical).
 *
 * Called once per accepted record, in the context of the logging call and outside the logger's
 * lock. If you log from interrupt handlers it must be safe to call there.
 */
typedef uint32_t (*eos_log_time_fn)(void *ctx);

/**
 * @brief Enter or leave the logger's critical section (see ::eos_log_set_lock).
 *
 * The library never nests the lock, so a plain non-recursive mutex is enough.
 */
typedef void (*eos_log_lock_fn)(void *ctx);

/** One registered sink. Internal to ::eos_log_t. */
typedef struct eos_log_sink {
    eos_log_sink_fn fn;        /**< output function */
    void *ctx;                 /**< passed back to `fn` */
    eos_log_level_t min_level; /**< records below this level are not sent to this sink */
} eos_log_sink_t;

/** One per-module threshold override. Internal to ::eos_log_t. */
typedef struct eos_log_module {
    const char *tag;       /**< module tag the override applies to */
    eos_log_level_t level; /**< threshold for that tag, replacing the global one */
} eos_log_module_t;

/**
 * A logger. Caller-owned; treat the fields as private. An all-zero logger is valid: threshold
 * TRACE, no sinks (so nothing is output), no clock, no lock, immediate mode. That is why the
 * default logger works without an explicit init call.
 */
typedef struct eos_log {
    eos_log_sink_t sinks[EOS_LOG_MAX_SINKS];       /**< first `sink_count` entries are in use */
    eos_log_module_t modules[EOS_LOG_MAX_MODULES]; /**< first `module_count` entries are in use */
    size_t sink_count;
    size_t module_count;
    eos_log_time_fn now;      /**< timestamp source or NULL */
    void *now_ctx;
    eos_log_lock_fn lock;     /**< NULL: no locking */
    eos_log_lock_fn unlock;
    void *lock_ctx;
    eos_log_record_t *ring;   /**< deferred-mode storage; NULL means immediate mode */
    size_t ring_capacity;     /**< records in `ring` */
    size_t ring_head;         /**< index of the next slot to reserve */
    size_t ring_tail;         /**< index of the oldest slot not yet flushed */
    size_t ring_count;        /**< slots reserved and not yet flushed */
    uint32_t dropped;         /**< records lost because the ring was full (saturating) */
    uint32_t dropped_reported; /**< value of `dropped` at the last drop notice */
    eos_log_level_t level;    /**< global threshold */
    bool flushing;            /**< true while ::eos_log_flush runs (a nested call does nothing) */
} eos_log_t;

/* ============================================================================================
 * Setup
 * ========================================================================================== */

/**
 * @brief Reset a logger to the all-zero state described at ::eos_log_t.
 * @return EOS_OK, or EOS_ERR_ARG when `log` is NULL.
 *
 * Not synchronised: call it before anything else uses the logger.
 */
eos_status_t eos_log_init(eos_log_t *log);

/**
 * @brief The default logger, used by the `EOS_LOG_<LEVEL>(tag, ...)` macros.
 *
 * This is the one global object in the eos libraries. It exists so that a module deep in a call
 * tree can log without a logger pointer being threaded through every function signature. It is
 * zero-initialised (valid and silent) and behaves like any other logger: configure it once at
 * start-up with the functions below. Code that wants no global uses its own ::eos_log_t and the
 * `EOS_LOG_<LEVEL>_TO(log, tag, ...)` macros.
 *
 * @return a pointer that is never NULL. O(1), safe anywhere.
 */
eos_log_t *eos_log_default(void);

/**
 * @brief Install the timestamp source (NULL removes it; records then carry timestamp 0).
 * @return EOS_OK, or EOS_ERR_ARG when `log` is NULL.
 */
eos_status_t eos_log_set_clock(eos_log_t *log, eos_log_time_fn now, void *ctx);

/**
 * @brief Install the critical-section callbacks, or remove them with two NULLs.
 *
 * Every read and write of logger state happens between `lock(ctx)` and `unlock(ctx)`. What to
 * install depends on who logs:
 *
 *  - Only one context ever touches the logger: nothing.
 *  - Threads (host, RTOS): a mutex. Do not log from interrupt handlers with a mutex lock.
 *  - Bare metal, interrupt handlers and main loop both log, **deferred mode**: `lock` saves the
 *    interrupt mask and disables interrupts, `unlock` restores it. The library then keeps
 *    interrupts off only for its own short bookkeeping (never while formatting, never while a
 *    sink runs). Do not combine an interrupt-disabling lock with immediate mode: the sinks
 *    would run with interrupts off.
 *
 * @return EOS_OK; EOS_ERR_ARG when `log` is NULL or exactly one of `lock`/`unlock` is NULL.
 *
 * Not synchronised itself: call it during start-up, before other contexts use the logger.
 */
eos_status_t eos_log_set_lock(eos_log_t *log, eos_log_lock_fn lock, eos_log_lock_fn unlock,
                              void *ctx);

/* ============================================================================================
 * Runtime filtering
 * ========================================================================================== */

/**
 * @brief Set the global threshold: records below `level` are discarded unless their tag has an
 *        override. `EOS_LOG_LEVEL_OFF` silences everything without an override.
 * @return EOS_OK; EOS_ERR_ARG when `log` is NULL or `level` is greater than EOS_LOG_LEVEL_OFF.
 *
 * O(1). Takes the lock.
 */
eos_status_t eos_log_set_level(eos_log_t *log, eos_log_level_t level);

/** @brief The global threshold. EOS_LOG_LEVEL_OFF for a NULL logger. O(1). Takes the lock. */
eos_log_level_t eos_log_get_level(const eos_log_t *log);

/**
 * @brief Give one module tag its own threshold, replacing the global one for that tag in either
 *        direction (quieter or more verbose). Setting a tag that already has an override
 *        changes it.
 *
 * Tags are compared as strings, so `"net"` in two source files is the same module. The pointer
 * is stored, not the characters: `tag` must stay valid while the override exists (a string
 * literal always is).
 *
 * @return EOS_OK; EOS_ERR_ARG when `log` or `tag` is NULL or `level` is greater than
 *         EOS_LOG_LEVEL_OFF; EOS_ERR_FULL when `EOS_LOG_MAX_MODULES` overrides already exist.
 *
 * O(EOS_LOG_MAX_MODULES) string comparisons. Takes the lock.
 */
eos_status_t eos_log_set_module_level(eos_log_t *log, const char *tag, eos_log_level_t level);

/**
 * @brief Remove a module's override; the tag follows the global threshold again.
 * @return EOS_OK; EOS_ERR_NOT_FOUND when the tag has no override; EOS_ERR_ARG for NULL.
 */
eos_status_t eos_log_clear_module_level(eos_log_t *log, const char *tag);

/**
 * @brief The threshold that applies to `tag`: its override if it has one, else the global one.
 *        EOS_LOG_LEVEL_OFF for a NULL logger. A NULL tag means "".
 */
eos_log_level_t eos_log_module_level(const eos_log_t *log, const char *tag);

/**
 * @brief Would a record with this level and tag be delivered to at least one sink right now?
 *
 * Use it to skip work that only exists to produce log arguments:
 * @code
 *     if (eos_log_enabled(eos_log_default(), EOS_LOG_LEVEL_DEBUG, "fs")) {
 *         EOS_LOG_DEBUG("fs", "free blocks: %u", count_free_blocks());   // expensive
 *     }
 * @endcode
 * False for a NULL logger and for `level` above EOS_LOG_LEVEL_FATAL. Takes the lock.
 */
bool eos_log_enabled(const eos_log_t *log, eos_log_level_t level, const char *tag);

/* ============================================================================================
 * Sinks
 * ========================================================================================== */

/**
 * @brief Register a sink. Sinks are called in registration order. A sink is identified by the
 *        pair (`fn`, `ctx`).
 * @return EOS_OK; EOS_ERR_ARG when `log` or `fn` is NULL or `min_level` is greater than
 *         EOS_LOG_LEVEL_OFF; EOS_ERR_EXISTS when the same (`fn`, `ctx`) is already registered;
 *         EOS_ERR_FULL when `EOS_LOG_MAX_SINKS` sinks are registered.
 *
 * O(EOS_LOG_MAX_SINKS). Takes the lock.
 */
eos_status_t eos_log_add_sink(eos_log_t *log, eos_log_sink_fn fn, void *ctx,
                              eos_log_level_t min_level);

/**
 * @brief Unregister a sink.
 * @return EOS_OK; EOS_ERR_NOT_FOUND when (`fn`, `ctx`) is not registered; EOS_ERR_ARG for NULL.
 *
 * In deferred mode a flush that is already running may still deliver to the removed sink until
 * it returns (it works from a snapshot of the sink table).
 */
eos_status_t eos_log_remove_sink(eos_log_t *log, eos_log_sink_fn fn, void *ctx);

/**
 * @brief Change the minimum level of a registered sink.
 * @return EOS_OK; EOS_ERR_NOT_FOUND; EOS_ERR_ARG for NULL or a level above EOS_LOG_LEVEL_OFF.
 */
eos_status_t eos_log_set_sink_level(eos_log_t *log, eos_log_sink_fn fn, void *ctx,
                                    eos_log_level_t min_level);

/* ============================================================================================
 * Deferred mode
 * ========================================================================================== */

/**
 * @brief Switch to deferred mode with `ring[0 .. capacity-1]` as storage, or back to immediate
 *        mode with `(NULL, 0)`.
 *
 * In deferred mode a logging call reserves the next free record in the ring under the lock,
 * formats the message directly into it outside the lock, and marks it complete under the lock.
 * Records leave the ring, oldest first, in ::eos_log_flush. When the ring is full the **new**
 * record is discarded and counted (::eos_log_dropped); the next flush reports the loss with a
 * WARN record tagged "eos_log". The ring must outlive the mode.
 *
 * @return EOS_OK; EOS_ERR_ARG when `log` is NULL or exactly one of `ring`/`capacity` is zero;
 *         EOS_ERR_BUSY when records are still waiting in the current ring (flush first).
 *
 * Takes the lock. Switch modes from the context that flushes, while no other context is in the
 * middle of a logging call.
 */
eos_status_t eos_log_set_deferred(eos_log_t *log, eos_log_record_t *ring, size_t capacity);

/** Pass as `max_records` to ::eos_log_flush to deliver everything that is waiting. */
#define EOS_LOG_FLUSH_ALL ((size_t)-1)

/**
 * @brief Deliver waiting records to the sinks, oldest first. Call it from the main loop or a
 *        low-priority task - from exactly one context, never from an interrupt handler.
 *
 * At most `max_records` records are delivered, and never more than were waiting when the call
 * started, so the call is bounded even while interrupts keep logging. Delivery stops early at a
 * record whose writer has not finished it (possible only when a thread was preempted in the
 * middle of a logging call); the next flush continues there. Sinks run without the lock held,
 * and may themselves log to this logger: those records are queued for a later flush.
 *
 * If records were dropped since the last notice, one extra WARN record
 * ("N log record(s) dropped: ring full", tag "eos_log") is delivered after the others. It is not
 * counted in the return value.
 *
 * @return the number of records delivered; 0 for a NULL logger, in immediate mode, for
 *         `max_records == 0`, and for a nested call from a sink.
 *
 * O(records delivered) plus the sinks' own cost.
 */
size_t eos_log_flush(eos_log_t *log, size_t max_records);

/** @brief Records waiting in the ring (including ones still being written). 0 in immediate mode. */
size_t eos_log_pending(const eos_log_t *log);

/** @brief Total records discarded because the ring was full, since init. Saturates at UINT32_MAX. */
uint32_t eos_log_dropped(const eos_log_t *log);

/* ============================================================================================
 * Logging calls (normally reached through the macros further down)
 * ========================================================================================== */

/**
 * @brief Format and log one record, printf style.
 *
 * Does nothing when `log` or `fmt` is NULL, when `level` is above EOS_LOG_LEVEL_FATAL, or when
 * the record is filtered out. A NULL `tag` is logged as "". `tag` and `file` are stored as
 * pointers: they must outlive the record (string literals and `__FILE__` do).
 *
 * Cost when filtered out: one lock/unlock pair, up to `EOS_LOG_MAX_MODULES` string comparisons
 * and `EOS_LOG_MAX_SINKS` level comparisons. Cost when accepted: that, plus one `vsnprintf` and
 * a second lock/unlock pair; in immediate mode the sinks run inside that second pair.
 *
 * **Interrupt handlers.** Immediate mode: not safe - the sinks run inside the call. Deferred
 * mode: safe, bounded and non-blocking, provided that (1) lock callbacks that mask interrupts
 * are installed whenever more than one context logs, (2) the clock callback is interrupt-safe,
 * and (3) the format string uses only conversions your C library formats without allocating or
 * locking (with newlib: integers, characters and strings; not floating point).
 * See the README, "Concurrency and interrupt safety".
 */
void eos_log_write(eos_log_t *log, eos_log_level_t level, const char *tag, const char *file,
                   int line, const char *fmt, ...) EOS_PRINTF_LIKE(6, 7);

/** @brief ::eos_log_write taking a `va_list`, for wrappers. `ap` is left indeterminate. */
void eos_log_vwrite(eos_log_t *log, eos_log_level_t level, const char *tag, const char *file,
                    int line, const char *fmt, va_list ap) EOS_PRINTF_LIKE(6, 0);

/**
 * @brief Log a ready-made string without any formatting (no `vsnprintf` call).
 *
 * The cheapest and most predictable way to log from an interrupt handler: the cost is one
 * bounded copy. Same filtering, truncation marking and NULL handling as ::eos_log_write.
 */
void eos_log_puts(eos_log_t *log, eos_log_level_t level, const char *tag, const char *file,
                  int line, const char *msg);

/**
 * @brief Log a block of memory as hex and ASCII, one record per 16 bytes (8 when
 *        `EOS_LOG_MSG_MAX` is below 80):
 * @verbatim
 *   0000: 45 4f 53 20 6c 6f 67 00 01 02 03 04 05 06 07 08  |EOS log.........|
 * @endverbatim
 * Does not use `vsnprintf`. Emits nothing for `len == 0` or a NULL `data`. Filtering is the same
 * as for ::eos_log_write. In deferred mode a 4 KiB dump is 256 records: size the ring for it or
 * dump less. If the ring fills up part-way the rest of the dump is abandoned (one drop counted).
 */
void eos_log_hexdump(eos_log_t *log, eos_log_level_t level, const char *tag, const void *data,
                     size_t len);

/* ============================================================================================
 * Helpers for sinks
 * ========================================================================================== */

/** @brief "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL", "OFF", or "?" for anything else. */
const char *eos_log_level_name(eos_log_level_t level);

/**
 * @brief Render a record as one line of text, for sinks that output text:
 * @verbatim
 *   [     12034] WARN  net: link down after 3 retries (eth.c:118)
 * @endverbatim
 * The timestamp is right-aligned in 10 columns, the tag part is omitted for an empty tag, and
 * the location part is omitted when the record has no file. Only the file name is printed, not
 * the directories in front of it. No newline is appended.
 *
 * @param rec record to render
 * @param buf destination
 * @param cap size of `buf`; output that does not fit is cut off
 * @return characters written, not counting the terminating NUL (which is always written when
 *         `cap > 0`). 0 when `rec` or `buf` is NULL or `cap` is 0.
 *
 * A pure function that does not use `vsnprintf`: safe in any context.
 */
size_t eos_log_format_line(const eos_log_record_t *rec, char *buf, size_t cap);

/* ============================================================================================
 * Logging macros
 * ========================================================================================== */

/**
 * @cond INTERNAL
 * Never defined and never called: it appears only inside `sizeof`, whose operand is not
 * evaluated (C11 6.5.3.4 paragraph 2). That gives a compiled-out log call three properties at
 * once: it generates no code and no data (so its format string is not in the binary), the
 * compiler still checks the format string against the arguments, and variables that are only
 * used for logging do not turn into "unused variable" warnings.
 */
int eos_log_unevaluated_(const eos_log_t *log, const char *tag, const char *fmt, ...)
    EOS_PRINTF_LIKE(3, 4);

#if EOS_LOG_WITH_LOCATION
#define EOS_LOG_FILE_ __FILE__
#define EOS_LOG_LINE_ __LINE__
#else
#define EOS_LOG_FILE_ ((const char *)0)
#define EOS_LOG_LINE_ 0
#endif

/* `...` starts at the format string, so a call without extra arguments does not leave a
 * trailing comma behind (C11 has no portable way to swallow one). */
#define EOS_LOG_EMIT_(log, level, tag, ...) \
    eos_log_write((log), (level), (tag), EOS_LOG_FILE_, EOS_LOG_LINE_, __VA_ARGS__)
#define EOS_LOG_DISCARD_(log, tag, ...) \
    ((void)sizeof(eos_log_unevaluated_((log), (tag), __VA_ARGS__)))
/** @endcond */

/**
 * @name Log to an explicit logger: `EOS_LOG_INFO_TO(&my_log, "tag", "x=%d", x);`
 *
 * Each macro is an expression of type `void`. When its level is below `EOS_LOG_COMPILE_LEVEL` it
 * compiles to nothing and **its arguments are not evaluated** - never put a side effect
 * (`i++`, a function that must run) in a log argument.
 * @{
 */
#if EOS_LOG_COMPILE_LEVEL <= EOS_LOG_LEVEL_TRACE
#define EOS_LOG_TRACE_TO(log, tag, ...) EOS_LOG_EMIT_(log, EOS_LOG_LEVEL_TRACE, tag, __VA_ARGS__)
#else
#define EOS_LOG_TRACE_TO(log, tag, ...) EOS_LOG_DISCARD_(log, tag, __VA_ARGS__)
#endif

#if EOS_LOG_COMPILE_LEVEL <= EOS_LOG_LEVEL_DEBUG
#define EOS_LOG_DEBUG_TO(log, tag, ...) EOS_LOG_EMIT_(log, EOS_LOG_LEVEL_DEBUG, tag, __VA_ARGS__)
#else
#define EOS_LOG_DEBUG_TO(log, tag, ...) EOS_LOG_DISCARD_(log, tag, __VA_ARGS__)
#endif

#if EOS_LOG_COMPILE_LEVEL <= EOS_LOG_LEVEL_INFO
#define EOS_LOG_INFO_TO(log, tag, ...) EOS_LOG_EMIT_(log, EOS_LOG_LEVEL_INFO, tag, __VA_ARGS__)
#else
#define EOS_LOG_INFO_TO(log, tag, ...) EOS_LOG_DISCARD_(log, tag, __VA_ARGS__)
#endif

#if EOS_LOG_COMPILE_LEVEL <= EOS_LOG_LEVEL_WARN
#define EOS_LOG_WARN_TO(log, tag, ...) EOS_LOG_EMIT_(log, EOS_LOG_LEVEL_WARN, tag, __VA_ARGS__)
#else
#define EOS_LOG_WARN_TO(log, tag, ...) EOS_LOG_DISCARD_(log, tag, __VA_ARGS__)
#endif

#if EOS_LOG_COMPILE_LEVEL <= EOS_LOG_LEVEL_ERROR
#define EOS_LOG_ERROR_TO(log, tag, ...) EOS_LOG_EMIT_(log, EOS_LOG_LEVEL_ERROR, tag, __VA_ARGS__)
#else
#define EOS_LOG_ERROR_TO(log, tag, ...) EOS_LOG_DISCARD_(log, tag, __VA_ARGS__)
#endif

#if EOS_LOG_COMPILE_LEVEL <= EOS_LOG_LEVEL_FATAL
#define EOS_LOG_FATAL_TO(log, tag, ...) EOS_LOG_EMIT_(log, EOS_LOG_LEVEL_FATAL, tag, __VA_ARGS__)
#else
#define EOS_LOG_FATAL_TO(log, tag, ...) EOS_LOG_DISCARD_(log, tag, __VA_ARGS__)
#endif
/** @} */

/**
 * @name Log to the default logger: `EOS_LOG_WARN("net", "retry %u of %u", n, max);`
 *
 * The first argument is the module tag, the second the printf-style format string.
 * @{
 */
#define EOS_LOG_TRACE(tag, ...) EOS_LOG_TRACE_TO(eos_log_default(), tag, __VA_ARGS__)
#define EOS_LOG_DEBUG(tag, ...) EOS_LOG_DEBUG_TO(eos_log_default(), tag, __VA_ARGS__)
#define EOS_LOG_INFO(tag, ...)  EOS_LOG_INFO_TO(eos_log_default(), tag, __VA_ARGS__)
#define EOS_LOG_WARN(tag, ...)  EOS_LOG_WARN_TO(eos_log_default(), tag, __VA_ARGS__)
#define EOS_LOG_ERROR(tag, ...) EOS_LOG_ERROR_TO(eos_log_default(), tag, __VA_ARGS__)
#define EOS_LOG_FATAL(tag, ...) EOS_LOG_FATAL_TO(eos_log_default(), tag, __VA_ARGS__)
/** @} */

#ifdef __cplusplus
}
#endif

#endif /* EOS_LOG_H */
