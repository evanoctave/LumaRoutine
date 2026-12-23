/**
 * @file fsm.c
 * @brief Implementation of the table-driven state machine declared in eos/fsm.h.
 */
#include "eos/fsm.h"

/* Counters stop at the maximum: a wrapped counter reading "0 lost events" would be a lie. */
static void add_saturating(uint32_t *counter, uint32_t amount)
{
    *counter = (amount > UINT32_MAX - *counter) ? UINT32_MAX : *counter + amount;
}

static bool is_initialized(const eos_fsm_t *fsm)
{
    return fsm != NULL && fsm->def != NULL;
}

static bool row_is_in_range(const eos_fsm_def_t *def, const eos_fsm_transition_t *row)
{
    bool from_ok = row->from == EOS_FSM_ANY || row->from < def->num_states;
    bool next_ok = row->next == EOS_FSM_STAY || row->next < def->num_states;

    return from_ok && next_ok && row->event < def->num_events;
}

eos_status_t eos_fsm_validate(const eos_fsm_def_t *def, size_t *bad_row)
{
    if (def == NULL || def->transitions == NULL || def->num_transitions == 0u) {
        return EOS_ERR_ARG;
    }
    if (def->num_states == 0u || def->num_states > EOS_FSM_MAX_STATES || def->num_events == 0u ||
        def->initial >= def->num_states) {
        return EOS_ERR_ARG;
    }
    for (size_t i = 0; i < def->num_transitions; i++) {
        if (!row_is_in_range(def, &def->transitions[i])) {
            if (bad_row != NULL) {
                *bad_row = i;
            }
            return EOS_ERR_RANGE;
        }
    }
    return EOS_OK;
}

eos_status_t eos_fsm_init(eos_fsm_t *fsm, const eos_fsm_def_t *def, void *ctx)
{
    if (fsm == NULL) {
        return EOS_ERR_ARG;
    }
    /* Cleared first, so that a failed init leaves def == NULL and every later call refuses. */
    *fsm = (eos_fsm_t){0};

    eos_status_t st = eos_fsm_validate(def, NULL);
    if (st != EOS_OK) {
        return st;
    }
    fsm->def = def;
    fsm->ctx = ctx;
    fsm->state = def->initial;
    return EOS_OK;
}

eos_status_t eos_fsm_set_trace(eos_fsm_t *fsm, eos_fsm_trace_fn trace, void *trace_ctx)
{
    if (fsm == NULL) {
        return EOS_ERR_ARG;
    }
    if (fsm->def == NULL) {
        return EOS_ERR_STATE;
    }
    fsm->trace = trace;
    fsm->trace_ctx = trace_ctx;
    return EOS_OK;
}

static void run_state_action(eos_fsm_t *fsm, eos_fsm_state_t state, bool entering)
{
    if (fsm->def->state_actions == NULL) {
        return;
    }
    const eos_fsm_state_actions_t *actions = &fsm->def->state_actions[state];
    eos_fsm_state_fn fn = entering ? actions->on_entry : actions->on_exit;

    if (fn != NULL) {
        fn(fsm, fsm->ctx);
    }
}

/* First match wins, so the order of the table is part of its meaning. */
static const eos_fsm_transition_t *find_row(const eos_fsm_t *fsm, eos_fsm_event_t event,
                                            uintptr_t data)
{
    const eos_fsm_def_t *def = fsm->def;

    for (size_t i = 0; i < def->num_transitions; i++) {
        const eos_fsm_transition_t *row = &def->transitions[i];

        if (row->event != event) {
            continue;
        }
        if (row->from != EOS_FSM_ANY && row->from != fsm->state) {
            continue;
        }
        /* The guard is tested last: it is user code and should only see candidate rows. */
        if (row->guard != NULL && !row->guard(fsm->ctx, event, data)) {
            continue;
        }
        return row;
    }
    return NULL;
}

static void fire(eos_fsm_t *fsm, const eos_fsm_transition_t *row, eos_fsm_event_t event,
                 uintptr_t data)
{
    const eos_fsm_state_t from = fsm->state;
    const bool external = row->next != EOS_FSM_STAY;

    if (external) {
        run_state_action(fsm, from, false);
    }
    if (row->action != NULL) {
        row->action(fsm, fsm->ctx, event, data);
    }
    if (external) {
        fsm->state = row->next;
        run_state_action(fsm, row->next, true);
    }
    if (fsm->trace != NULL) {
        size_t index = (size_t)(row - fsm->def->transitions);
        fsm->trace(fsm->trace_ctx, fsm, from, event, fsm->state, index);
    }
}

/* Returns true if a row accepted the event. */
static bool process_one(eos_fsm_t *fsm, eos_fsm_event_t event, uintptr_t data)
{
    const eos_fsm_transition_t *row = find_row(fsm, event, data);

    if (row != NULL) {
        fire(fsm, row, event, data);
        return true;
    }
    add_saturating(&fsm->unhandled, 1u);
    if (fsm->def->on_unhandled != NULL) {
        fsm->def->on_unhandled(fsm, fsm->ctx, event, data);
    }
    return false;
}

static eos_status_t drain_queue(eos_fsm_t *fsm)
{
    uint32_t processed = 0u;

    while (fsm->queue_count > 0u) {
        /* The budget turns "actions post in a cycle" from a hang into an error code. */
        if (processed >= (uint32_t)EOS_FSM_MAX_FOLLOWUPS) {
            add_saturating(&fsm->dropped, fsm->queue_count);
            fsm->queue_count = 0u;
            return EOS_ERR_OVERFLOW;
        }
        /* Copy and release the slot before processing: callbacks may post into it. */
        const eos_fsm_queued_t next = fsm->queue[fsm->queue_head];
        fsm->queue_head = (uint8_t)((fsm->queue_head + 1u) % EOS_FSM_QUEUE_CAPACITY);
        fsm->queue_count--;

        (void)process_one(fsm, next.event, next.data);
        processed++;
    }
    return EOS_OK;
}

eos_status_t eos_fsm_start(eos_fsm_t *fsm)
{
    if (fsm == NULL) {
        return EOS_ERR_ARG;
    }
    if (fsm->def == NULL || fsm->started) {
        return EOS_ERR_STATE;
    }
    fsm->started = true;
    fsm->busy = true;
    run_state_action(fsm, fsm->state, true);
    eos_status_t st = drain_queue(fsm);
    fsm->busy = false;
    return st;
}

eos_status_t eos_fsm_dispatch(eos_fsm_t *fsm, eos_fsm_event_t event, uintptr_t data)
{
    if (fsm == NULL) {
        return EOS_ERR_ARG;
    }
    if (fsm->def == NULL || !fsm->started) {
        return EOS_ERR_STATE;
    }
    if (event >= fsm->def->num_events) {
        return EOS_ERR_ARG;
    }
    if (fsm->busy) {
        return EOS_ERR_BUSY;
    }
    fsm->busy = true;
    const bool handled = process_one(fsm, event, data);
    eos_status_t st = drain_queue(fsm);
    fsm->busy = false;

    if (st != EOS_OK) {
        return st;
    }
    return handled ? EOS_OK : EOS_ERR_NOT_FOUND;
}

eos_status_t eos_fsm_post(eos_fsm_t *fsm, eos_fsm_event_t event, uintptr_t data)
{
    if (fsm == NULL) {
        return EOS_ERR_ARG;
    }
    if (fsm->def == NULL) {
        return EOS_ERR_STATE;
    }
    if (event >= fsm->def->num_events) {
        return EOS_ERR_ARG;
    }
    if (!fsm->busy) {
        return EOS_ERR_STATE;
    }
    if (fsm->queue_count >= EOS_FSM_QUEUE_CAPACITY) {
        add_saturating(&fsm->dropped, 1u);
        return EOS_ERR_FULL;
    }
    unsigned tail = (fsm->queue_head + (unsigned)fsm->queue_count) % EOS_FSM_QUEUE_CAPACITY;
    fsm->queue[tail].event = event;
    fsm->queue[tail].data = data;
    fsm->queue_count++;
    return EOS_OK;
}

eos_fsm_state_t eos_fsm_state(const eos_fsm_t *fsm)
{
    return is_initialized(fsm) ? fsm->state : EOS_FSM_ANY;
}

void *eos_fsm_context(const eos_fsm_t *fsm)
{
    return (fsm != NULL) ? fsm->ctx : NULL;
}

const char *eos_fsm_state_name(const eos_fsm_t *fsm, eos_fsm_state_t state)
{
    if (!is_initialized(fsm) || fsm->def->state_names == NULL || state >= fsm->def->num_states ||
        fsm->def->state_names[state] == NULL) {
        return "?";
    }
    return fsm->def->state_names[state];
}

const char *eos_fsm_event_name(const eos_fsm_t *fsm, eos_fsm_event_t event)
{
    if (!is_initialized(fsm) || fsm->def->event_names == NULL || event >= fsm->def->num_events ||
        fsm->def->event_names[event] == NULL) {
        return "?";
    }
    return fsm->def->event_names[event];
}

uint32_t eos_fsm_unhandled_count(const eos_fsm_t *fsm)
{
    return (fsm != NULL) ? fsm->unhandled : 0u;
}

uint32_t eos_fsm_dropped_count(const eos_fsm_t *fsm)
{
    return (fsm != NULL) ? fsm->dropped : 0u;
}
