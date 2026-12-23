/**
 * @file fsm.h
 * @brief Table-driven finite state machine engine (flat, run-to-completion).
 *
 * A machine is described by constant data - a transition table plus optional per-state entry and
 * exit actions - and executed by this small engine. Because the description is `const`, it can
 * live in flash; only the instance (::eos_fsm_t) needs RAM.
 *
 * @code
 *     enum { ST_OFF, ST_ON, ST_COUNT };
 *     enum { EV_TOGGLE, EV_COUNT };
 *
 *     static const eos_fsm_transition_t rows[] = {
 *         // from     event      next    guard  action
 *         { ST_OFF,  EV_TOGGLE, ST_ON,  NULL,  lamp_on  },
 *         { ST_ON,   EV_TOGGLE, ST_OFF, NULL,  lamp_off },
 *     };
 *     static const eos_fsm_def_t def = {
 *         .transitions = rows, .num_transitions = 2,
 *         .num_states = ST_COUNT, .num_events = EV_COUNT, .initial = ST_OFF,
 *     };
 *
 *     eos_fsm_t fsm;
 *     eos_fsm_init(&fsm, &def, &lamp);     // validates the table
 *     eos_fsm_start(&fsm);                 // runs the entry action of the initial state
 *     eos_fsm_dispatch(&fsm, EV_TOGGLE, 0);
 * @endcode
 *
 * What happens when an event is dispatched:
 *  1. The table is scanned top to bottom for the first row whose `event` matches, whose `from` is
 *     the current state or ::EOS_FSM_ANY, and whose guard (if any) returns true.
 *  2. If no row matches, the event is *unhandled*: the state does not change, the optional
 *     `on_unhandled` hook runs and the dispatch reports ::EOS_ERR_NOT_FOUND.
 *  3. Otherwise, if the row's `next` is ::EOS_FSM_STAY, only the row's action runs (an *internal*
 *     transition). For any other `next` - including the current state itself - the order is:
 *     exit action of the current state, the row's action, state change, entry action of the new
 *     state (an *external* transition).
 *  4. Events posted by callbacks with eos_fsm_post() are processed, in FIFO order, before
 *     eos_fsm_dispatch() returns (run-to-completion: one event is completely finished before the
 *     next one starts).
 *
 * Not hierarchical: there are no nested states, no history and no orthogonal regions. See the
 * README for what to do when a machine outgrows a flat table.
 *
 * Freestanding-safe: needs only `<stdbool.h>`, `<stddef.h>`, `<stdint.h>`. No dynamic allocation,
 * no global state. Not thread-safe: each instance must be used from one context at a time.
 */
#ifndef EOS_FSM_H
#define EOS_FSM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Number of follow-up events one instance can hold while a dispatch is in progress.
 *
 * This sets the size of an array inside ::eos_fsm_t, so every source file that includes this
 * header AND `fsm.c` must see the same value. Override it only on the compiler command line for
 * the whole build (`-DEOS_FSM_QUEUE_CAPACITY=8`), never with a `#define` in a single file.
 */
#ifndef EOS_FSM_QUEUE_CAPACITY
#define EOS_FSM_QUEUE_CAPACITY 4
#endif

/**
 * Upper bound on the number of follow-up events processed by one eos_fsm_dispatch() or
 * eos_fsm_start() call. It exists so that a machine whose actions post events in a cycle cannot
 * hang the caller: the call stops with ::EOS_ERR_OVERFLOW instead. Only `fsm.c` uses the value.
 */
#ifndef EOS_FSM_MAX_FOLLOWUPS
#define EOS_FSM_MAX_FOLLOWUPS 32
#endif

#if (EOS_FSM_QUEUE_CAPACITY < 1) || (EOS_FSM_QUEUE_CAPACITY > 255)
#error "EOS_FSM_QUEUE_CAPACITY must be in 1..255"
#endif
#if (EOS_FSM_MAX_FOLLOWUPS < 1)
#error "EOS_FSM_MAX_FOLLOWUPS must be at least 1"
#endif

/** A state number: 0 .. num_states-1. Define your states as an enum starting at 0. */
typedef uint8_t eos_fsm_state_t;

/** An event number: 0 .. num_events-1. Define your events as an enum starting at 0. */
typedef uint8_t eos_fsm_event_t;

/** In the `from` column: the row applies in every state. */
#define EOS_FSM_ANY ((eos_fsm_state_t)0xFFu)

/** In the `next` column: internal transition - run the action only, no exit and no entry. */
#define EOS_FSM_STAY ((eos_fsm_state_t)0xFEu)

/** Largest allowed `num_states` (0xFE and 0xFF are taken by the two markers above). */
#define EOS_FSM_MAX_STATES 254u

/** Largest allowed `num_events`. */
#define EOS_FSM_MAX_EVENTS 255u

/** A machine instance. Defined below; callers allocate it but use it only through the API. */
typedef struct eos_fsm eos_fsm_t;

/**
 * Guard: decides whether a row may fire. Guards are called while the engine is still searching
 * the table, possibly several per event, so they must only read: no side effects and no
 * eos_fsm_post(). That is why the context arrives as a pointer to const.
 *
 * @param ctx    the context given to eos_fsm_init().
 * @param event  the event being dispatched.
 * @param data   the event's data word (see eos_fsm_dispatch()).
 * @return true to let the row fire, false to keep searching.
 */
typedef bool (*eos_fsm_guard_fn)(const void *ctx, eos_fsm_event_t event, uintptr_t data);

/**
 * Transition action. Runs after the exit action of the source state and before the entry action
 * of the target state; eos_fsm_state() still reports the source state. May call eos_fsm_post().
 * Must not call eos_fsm_dispatch() on the same instance (it would be refused with
 * ::EOS_ERR_BUSY).
 */
typedef void (*eos_fsm_action_fn)(eos_fsm_t *fsm, void *ctx, eos_fsm_event_t event,
                                  uintptr_t data);

/** Entry or exit action of a state. May call eos_fsm_post(). */
typedef void (*eos_fsm_state_fn)(eos_fsm_t *fsm, void *ctx);

/**
 * Trace callback, called once after every transition that fired (never for unhandled events).
 *
 * @param trace_ctx the pointer given to eos_fsm_set_trace().
 * @param fsm       the machine; use eos_fsm_state_name() / eos_fsm_event_name() for text.
 * @param from      state before the transition.
 * @param event     event that caused it.
 * @param to        state after it (equal to `from` for internal and self transitions).
 * @param row       index of the row that fired in the transition table. Tests use it to measure
 *                  transition coverage ("did every row fire at least once?").
 */
typedef void (*eos_fsm_trace_fn)(void *trace_ctx, const eos_fsm_t *fsm, eos_fsm_state_t from,
                                 eos_fsm_event_t event, eos_fsm_state_t to, size_t row);

/**
 * One row of the transition table.
 *
 * The three one-byte fields come first so that a row is 12 bytes on a 32-bit target (3 bytes +
 * 1 byte padding + two 4-byte pointers); putting `next` last would make it 16.
 */
typedef struct eos_fsm_transition {
    eos_fsm_state_t from;     /**< Source state, or ::EOS_FSM_ANY. */
    eos_fsm_event_t event;    /**< Event that triggers the row. */
    eos_fsm_state_t next;     /**< Target state, or ::EOS_FSM_STAY for an internal transition. */
    eos_fsm_guard_fn guard;   /**< Optional condition; NULL means "always". */
    eos_fsm_action_fn action; /**< Optional transition action; NULL means "none". */
} eos_fsm_transition_t;

/** Optional per-state actions. Either pointer may be NULL. */
typedef struct eos_fsm_state_actions {
    eos_fsm_state_fn on_entry; /**< Runs every time the state is entered, including at start. */
    eos_fsm_state_fn on_exit;  /**< Runs every time the state is left. */
} eos_fsm_state_actions_t;

/**
 * The complete, constant description of a machine. Declare it `static const` so it is placed in
 * read-only memory. It must outlive every instance initialized from it.
 */
typedef struct eos_fsm_def {
    const eos_fsm_transition_t *transitions; /**< Transition table; required. */
    size_t num_transitions;                  /**< Number of rows; at least 1. */
    /** Entry/exit actions indexed by state, `num_states` elements; NULL if no state has any. */
    const eos_fsm_state_actions_t *state_actions;
    /** Optional names indexed by state, `num_states` elements; NULL for none. */
    const char *const *state_names;
    /** Optional names indexed by event, `num_events` elements; NULL for none. */
    const char *const *event_names;
    /**
     * Optional hook for an event that no row accepted in the current state. Called with the
     * same arguments an action would get; eos_fsm_state() reports the (unchanged) state.
     */
    eos_fsm_action_fn on_unhandled;
    uint8_t num_states;      /**< States are 0 .. num_states-1; 1 .. ::EOS_FSM_MAX_STATES. */
    uint8_t num_events;      /**< Events are 0 .. num_events-1; at least 1. */
    eos_fsm_state_t initial; /**< State the machine is in after eos_fsm_init(). */
} eos_fsm_def_t;

/** One queued follow-up event (private to the engine). */
typedef struct eos_fsm_queued {
    uintptr_t data;
    eos_fsm_event_t event;
} eos_fsm_queued_t;

/**
 * Machine instance. The fields are visible only so that the caller can allocate the object
 * (statically, on the stack, inside another struct); treat them as private and use the functions
 * below. Initialize with eos_fsm_init() before any other call.
 */
struct eos_fsm {
    const eos_fsm_def_t *def;   /**< Description this instance runs; NULL until initialized. */
    void *ctx;                  /**< Caller context passed to every callback. */
    eos_fsm_trace_fn trace;     /**< Optional trace callback. */
    void *trace_ctx;            /**< Context for the trace callback. */
    uint32_t unhandled;         /**< Events no row accepted (saturating). */
    uint32_t dropped;           /**< Follow-up events lost (saturating). */
    eos_fsm_queued_t queue[EOS_FSM_QUEUE_CAPACITY]; /**< Circular FIFO of follow-up events. */
    uint8_t queue_head;         /**< Index of the oldest queued event. */
    uint8_t queue_count;        /**< Number of queued events. */
    eos_fsm_state_t state;      /**< Current state. */
    bool started;               /**< eos_fsm_start() has run. */
    bool busy;                  /**< A dispatch is in progress (re-entrancy guard). */
};

/**
 * @brief Check a machine description without creating an instance.
 *
 * Verifies that the required pointers are present, the counts are within limits, the initial
 * state exists and every row refers only to existing states and events. It cannot check the
 * lengths of the optional `state_actions`, `state_names` and `event_names` arrays - those are
 * the caller's responsibility.
 *
 * @param def      description to check.
 * @param bad_row  optional (may be NULL). Written only when the result is ::EOS_ERR_RANGE: the
 *                 index of the first offending row.
 * @retval EOS_OK         the description is usable.
 * @retval EOS_ERR_ARG    `def` or `def->transitions` is NULL, `num_transitions` is 0,
 *                        `num_states` is 0 or above ::EOS_FSM_MAX_STATES, `num_events` is 0, or
 *                        `initial` is not a state.
 * @retval EOS_ERR_RANGE  a row names a state or event that does not exist (`*bad_row` set).
 *
 * Complexity O(rows). Does not block. Pure function of constant data: safe from any context.
 */
eos_status_t eos_fsm_validate(const eos_fsm_def_t *def, size_t *bad_row);

/**
 * @brief Initialize an instance: validate the description and enter the "not started" condition.
 *
 * No callback runs here; the machine sits in `def->initial` without having executed its entry
 * action until eos_fsm_start() is called. Calling eos_fsm_init() again on a used instance resets
 * it completely (state, counters, trace callback).
 *
 * @param fsm  instance storage, owned by the caller.
 * @param def  constant description; must stay valid as long as the instance is used.
 * @param ctx  passed unchanged to every guard, action and state action; may be NULL.
 * @return ::EOS_OK, ::EOS_ERR_ARG if `fsm` is NULL, or any error of eos_fsm_validate(). On error
 *         the instance is left unusable (every later call reports ::EOS_ERR_STATE).
 *
 * Complexity O(rows). Does not block. Safe from an interrupt handler, but no other call on the
 * same instance may run concurrently.
 */
eos_status_t eos_fsm_init(eos_fsm_t *fsm, const eos_fsm_def_t *def, void *ctx);

/**
 * @brief Install or remove (`trace == NULL`) the trace callback.
 *
 * @retval EOS_OK         done.
 * @retval EOS_ERR_ARG    `fsm` is NULL.
 * @retval EOS_ERR_STATE  the instance is not initialized.
 *
 * O(1). Does not block. Same context rule as eos_fsm_dispatch().
 */
eos_status_t eos_fsm_set_trace(eos_fsm_t *fsm, eos_fsm_trace_fn trace, void *trace_ctx);

/**
 * @brief Start the machine: run the entry action of the initial state, then process any events
 *        that action posted.
 *
 * Separate from eos_fsm_init() so that tables can be validated early in boot while entry actions
 * (which typically touch hardware) run only when the rest of the system is ready.
 *
 * @retval EOS_OK            started.
 * @retval EOS_ERR_ARG       `fsm` is NULL.
 * @retval EOS_ERR_STATE     not initialized, or already started.
 * @retval EOS_ERR_OVERFLOW  follow-up events were still being posted after
 *                           ::EOS_FSM_MAX_FOLLOWUPS of them had been processed; the rest were
 *                           discarded. The machine is started and in a valid state.
 *
 * Complexity and context rules as for eos_fsm_dispatch().
 */
eos_status_t eos_fsm_start(eos_fsm_t *fsm);

/**
 * @brief Give one event to the machine and run it to completion.
 *
 * Processes `event`, then every follow-up event posted by callbacks, before returning.
 *
 * @param fsm    started instance.
 * @param event  event number, below `num_events`.
 * @param data   one machine word that travels with the event to guards and actions: a small
 *               value (a received byte, a key code) or a pointer converted to `uintptr_t`. The
 *               engine never interprets it. If it is a pointer, the caller keeps the object
 *               alive until this function returns.
 *
 * @retval EOS_OK             a row fired for `event`.
 * @retval EOS_ERR_NOT_FOUND  no row accepted `event` in the current state (the "illegal event"
 *                            case). The state is unchanged, the unhandled counter was
 *                            incremented and `on_unhandled` was called if set. Whether this is an
 *                            error or a normal "ignore" is the application's decision.
 * @retval EOS_ERR_ARG        `fsm` is NULL or `event` is not below `num_events` (nothing ran).
 * @retval EOS_ERR_STATE      the instance is not initialized or not started (nothing ran).
 * @retval EOS_ERR_BUSY       called from inside a callback of the same instance (nothing ran);
 *                            use eos_fsm_post() there instead.
 * @retval EOS_ERR_OVERFLOW   more than ::EOS_FSM_MAX_FOLLOWUPS follow-up events; the remaining
 *                            ones were discarded and counted as dropped. Takes priority over the
 *                            two results above.
 *
 * The return value describes `event` itself. Follow-up events that turn out to be unhandled are
 * reported only through `on_unhandled` and eos_fsm_unhandled_count().
 *
 * Complexity: O(rows) table scan per processed event, plus the callbacks; at most
 * 1 + ::EOS_FSM_MAX_FOLLOWUPS events per call. Blocks only if a callback blocks.
 *
 * Context: the engine takes no locks and disables no interrupts. All calls on one instance must
 * come from the same context (the main loop, one task, or one interrupt handler). It may run in
 * an interrupt handler only if every callback of the machine is fit to run there. To feed a
 * machine from several contexts, put the events in a queue and dispatch from one place.
 */
eos_status_t eos_fsm_dispatch(eos_fsm_t *fsm, eos_fsm_event_t event, uintptr_t data);

/**
 * @brief Queue a follow-up event from inside an action, an entry/exit action or the unhandled
 *        hook. It is processed after the current event is finished and before the surrounding
 *        eos_fsm_dispatch() / eos_fsm_start() returns, in FIFO order.
 *
 * @retval EOS_OK         queued.
 * @retval EOS_ERR_ARG    `fsm` is NULL or `event` is not below `num_events`.
 * @retval EOS_ERR_STATE  not called from inside a callback of this instance (there is no
 *                        dispatch in progress that would process the event).
 * @retval EOS_ERR_FULL   ::EOS_FSM_QUEUE_CAPACITY events are already waiting; the event was not
 *                        queued and the dropped counter was incremented.
 *
 * O(1). Does not block. Runs in whatever context the surrounding dispatch runs in.
 */
eos_status_t eos_fsm_post(eos_fsm_t *fsm, eos_fsm_event_t event, uintptr_t data);

/**
 * @brief Current state. Inside a transition action this is still the source state; inside an
 *        entry action it is the state being entered.
 * @return the state, or ::EOS_FSM_ANY (which is never a valid state) if `fsm` is NULL or not
 *         initialized.
 *
 * O(1). Does not block. One byte read: safe from any context for monitoring purposes.
 */
eos_fsm_state_t eos_fsm_state(const eos_fsm_t *fsm);

/**
 * @brief The context pointer given to eos_fsm_init() (NULL if `fsm` is NULL).
 *
 * O(1). Does not block. Safe from any context.
 */
void *eos_fsm_context(const eos_fsm_t *fsm);

/**
 * @brief Name of a state from the optional `state_names` table.
 * @return the name; `"?"` if `fsm` is NULL or not initialized, there is no table, `state` is out
 *         of range or the table entry is NULL. Never NULL, so it can go straight into a log.
 *
 * O(1). Does not block. Safe from any context.
 */
const char *eos_fsm_state_name(const eos_fsm_t *fsm, eos_fsm_state_t state);

/**
 * @brief Name of an event from the optional `event_names` table. Same rules as
 *        eos_fsm_state_name().
 */
const char *eos_fsm_event_name(const eos_fsm_t *fsm, eos_fsm_event_t event);

/**
 * @brief Number of events (direct or follow-up) that no row accepted since eos_fsm_init().
 *        Stops at UINT32_MAX instead of wrapping. Returns 0 if `fsm` is NULL.
 *
 * O(1). Does not block. Same context rule as eos_fsm_dispatch() for an exact value.
 */
uint32_t eos_fsm_unhandled_count(const eos_fsm_t *fsm);

/**
 * @brief Number of follow-up events lost since eos_fsm_init(): posts refused because the queue
 *        was full, plus events discarded by the ::EOS_FSM_MAX_FOLLOWUPS limit. A non-zero value
 *        means the queue is too small or the machine posts in a cycle. Stops at UINT32_MAX.
 *        Returns 0 if `fsm` is NULL.
 *
 * O(1). Does not block. Same context rule as eos_fsm_dispatch() for an exact value.
 */
uint32_t eos_fsm_dropped_count(const eos_fsm_t *fsm);

#ifdef __cplusplus
}
#endif

#endif /* EOS_FSM_H */
