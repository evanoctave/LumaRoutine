/**
 * @file test_fsm.c
 * @brief Engine tests: validation, callback order, unhandled events, the follow-up queue and a
 *        randomized comparison with a lookup-table model.
 */
#include "utest.h"

#include "eos/fsm.h"

enum { A, B, C, NSTATES };
enum { GO, SELF, TOUCH, RESET, NOPE, CHAIN, GUARDED, NEVENTS };

/* Callbacks append one letter each, so a whole execution order is one string comparison. */
typedef struct {
    char log[128];
    size_t len;
    bool allow;
    uintptr_t seen_data;
    eos_fsm_event_t post_on_action[8];
    size_t n_post_on_action;
    eos_status_t post_result[8];
    eos_status_t inner_dispatch;
    int post_forever;
} ctx_t;

static void note(ctx_t *c, char ch)
{
    if (c->len + 1u < sizeof(c->log)) {
        c->log[c->len++] = ch;
        c->log[c->len] = '\0';
    }
}

static void in_a(eos_fsm_t *f, void *c) { (void)f; note(c, 'A'); }
static void out_a(eos_fsm_t *f, void *c) { (void)f; note(c, 'a'); }
static void in_b(eos_fsm_t *f, void *c) { (void)f; note(c, 'B'); }
static void out_b(eos_fsm_t *f, void *c) { (void)f; note(c, 'b'); }

static void act(eos_fsm_t *f, void *vc, eos_fsm_event_t ev, uintptr_t data)
{
    ctx_t *c = vc;
    (void)ev;
    note(c, '!');
    c->seen_data = data;
    for (size_t i = 0; i < c->n_post_on_action; i++) {
        c->post_result[i] = eos_fsm_post(f, c->post_on_action[i], 100u + i);
    }
    c->n_post_on_action = 0;
    c->inner_dispatch = eos_fsm_dispatch(f, GO, 0);
    if (c->post_forever != 0) {
        (void)eos_fsm_post(f, TOUCH, 0);
    }
}

static void lost(eos_fsm_t *f, void *vc, eos_fsm_event_t ev, uintptr_t data)
{
    (void)f;
    (void)ev;
    (void)data;
    note(vc, '?');
}

static bool allowed(const void *vc, eos_fsm_event_t ev, uintptr_t data)
{
    const ctx_t *c = vc;
    (void)ev;
    (void)data;
    return c->allow;
}

static const eos_fsm_transition_t rows[] = {
    {A, GO, B, NULL, act},                    /* 0 */
    {B, GO, C, NULL, act},                    /* 1 */
    {C, GO, A, NULL, act},                    /* 2 */
    {A, SELF, A, NULL, act},                  /* 3 */
    {EOS_FSM_ANY, TOUCH, EOS_FSM_STAY, NULL, act}, /* 4 */
    {EOS_FSM_ANY, RESET, A, NULL, NULL},      /* 5 */
    {A, GUARDED, C, allowed, NULL},           /* 6 */
    {A, GUARDED, B, NULL, NULL},              /* 7 */
    {A, CHAIN, EOS_FSM_STAY, NULL, act},      /* 8 */
};
#define NROWS (sizeof(rows) / sizeof(rows[0]))

static const eos_fsm_state_actions_t actions[NSTATES] = {{in_a, out_a}, {in_b, out_b}, {0, 0}};
static const char *const snames[NSTATES] = {"A", "B", NULL};
static const char *const enames[NEVENTS] = {"GO", "SELF", "TOUCH", "RESET", "NOPE", "CHAIN"};

static const eos_fsm_def_t def = {
    .transitions = rows, .num_transitions = NROWS, .state_actions = actions,
    .state_names = snames, .event_names = enames, .on_unhandled = lost,
    .num_states = NSTATES, .num_events = NEVENTS, .initial = A,
};

static void start(eos_fsm_t *f, ctx_t *c)
{
    *c = (ctx_t){0};
    EXPECT_EQ_INT(EOS_OK, eos_fsm_init(f, &def, c));
    EXPECT_EQ_INT(EOS_OK, eos_fsm_start(f));
    c->len = 0;
    c->log[0] = '\0';
}

TEST(validate_rejects_bad_definitions)
{
    eos_fsm_def_t d = def;
    size_t bad = 99;

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_validate(NULL, NULL));
    d.transitions = NULL;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_validate(&d, NULL));
    d = def;
    d.num_transitions = 0;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_validate(&d, NULL));
    d = def;
    d.num_states = 0;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_validate(&d, NULL));
    d = def;
    d.num_states = 255;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_validate(&d, NULL));
    d = def;
    d.num_events = 0;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_validate(&d, NULL));
    d = def;
    d.initial = NSTATES;
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_validate(&d, &bad));
    EXPECT_EQ_UINT(99, bad);

    const eos_fsm_transition_t wrong[3][2] = {
        {{A, GO, B, NULL, NULL}, {NSTATES, GO, B, NULL, NULL}},
        {{A, GO, B, NULL, NULL}, {A, NEVENTS, B, NULL, NULL}},
        {{A, GO, B, NULL, NULL}, {A, GO, NSTATES, NULL, NULL}},
    };
    for (int i = 0; i < 3; i++) {
        d = def;
        d.transitions = wrong[i];
        d.num_transitions = 2;
        bad = 99;
        EXPECT_EQ_INT(EOS_ERR_RANGE, eos_fsm_validate(&d, &bad));
        EXPECT_EQ_UINT(1, bad);
        EXPECT_EQ_INT(EOS_ERR_RANGE, eos_fsm_validate(&d, NULL));
    }
}

TEST(largest_state_and_event_numbers_work)
{
    static const eos_fsm_transition_t big[] = {{253, 254, 0, NULL, NULL}};
    const eos_fsm_def_t d = {.transitions = big, .num_transitions = 1,
                             .num_states = 254, .num_events = 255, .initial = 253};
    eos_fsm_t f;
    EXPECT_EQ_INT(EOS_OK, eos_fsm_init(&f, &d, NULL));
    EXPECT_EQ_INT(EOS_OK, eos_fsm_start(&f));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_dispatch(&f, 255, 0));
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, 254, 0));
    EXPECT_EQ_INT(0, eos_fsm_state(&f));
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_fsm_dispatch(&f, 254, 0));
    EXPECT_EQ_STR("?", eos_fsm_state_name(&f, 0));
    EXPECT_EQ_STR("?", eos_fsm_event_name(&f, 0));
}

TEST(failed_init_leaves_instance_unusable)
{
    eos_fsm_t f;
    eos_fsm_def_t d = def;
    ctx_t c = {0};
    d.initial = NSTATES;

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_init(NULL, &def, &c));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_init(&f, &d, &c));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_fsm_start(&f));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_fsm_dispatch(&f, GO, 0));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_fsm_post(&f, GO, 0));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_fsm_set_trace(&f, NULL, NULL));
    EXPECT_EQ_INT(EOS_FSM_ANY, eos_fsm_state(&f));
    EXPECT_NULL(eos_fsm_context(&f));
    EXPECT_EQ_STR("?", eos_fsm_state_name(&f, A));
    EXPECT_EQ_STR("?", eos_fsm_event_name(&f, GO));
}

TEST(null_instance_is_harmless)
{
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_start(NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_dispatch(NULL, GO, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_post(NULL, GO, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_set_trace(NULL, NULL, NULL));
    EXPECT_EQ_INT(EOS_FSM_ANY, eos_fsm_state(NULL));
    EXPECT_NULL(eos_fsm_context(NULL));
    EXPECT_EQ_STR("?", eos_fsm_state_name(NULL, A));
    EXPECT_EQ_STR("?", eos_fsm_event_name(NULL, GO));
    EXPECT_EQ_UINT(0, eos_fsm_unhandled_count(NULL));
    EXPECT_EQ_UINT(0, eos_fsm_dropped_count(NULL));
}

TEST(lifecycle_and_accessors)
{
    eos_fsm_t f;
    ctx_t c = {0};
    EXPECT_EQ_INT(EOS_OK, eos_fsm_init(&f, &def, &c));
    EXPECT_EQ_STR("", c.log); /* init runs no callback */
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_fsm_dispatch(&f, GO, 0));
    EXPECT_EQ_INT(EOS_OK, eos_fsm_start(&f));
    EXPECT_EQ_STR("A", c.log);
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_fsm_start(&f));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_dispatch(&f, NEVENTS, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_fsm_post(&f, NEVENTS, 0));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_fsm_post(&f, GO, 0)); /* not inside a callback */
    EXPECT_EQ_PTR(&c, eos_fsm_context(&f));
    EXPECT_EQ_STR("B", eos_fsm_state_name(&f, B));
    EXPECT_EQ_STR("?", eos_fsm_state_name(&f, C));      /* NULL entry */
    EXPECT_EQ_STR("?", eos_fsm_state_name(&f, NSTATES));
    EXPECT_EQ_STR("GO", eos_fsm_event_name(&f, GO));
    EXPECT_EQ_STR("?", eos_fsm_event_name(&f, GUARDED)); /* NULL entry */
    EXPECT_EQ_STR("?", eos_fsm_event_name(&f, NEVENTS));
}

TEST(external_self_and_internal_transitions_differ)
{
    eos_fsm_t f;
    ctx_t c;
    start(&f, &c);
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, GO, 7));
    EXPECT_EQ_STR("a!B", c.log);
    EXPECT_EQ_UINT(7, c.seen_data);
    EXPECT_EQ_INT(B, eos_fsm_state(&f));
    EXPECT_EQ_INT(EOS_ERR_BUSY, c.inner_dispatch);

    start(&f, &c);
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, SELF, 0));
    EXPECT_EQ_STR("a!A", c.log);

    start(&f, &c);
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, TOUCH, 0));
    EXPECT_EQ_STR("!", c.log);
    EXPECT_EQ_INT(A, eos_fsm_state(&f));
}

TEST(guard_and_row_order_select_the_transition)
{
    eos_fsm_t f;
    ctx_t c;
    start(&f, &c);
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, GUARDED, 0));
    EXPECT_EQ_INT(B, eos_fsm_state(&f));
    start(&f, &c);
    c.allow = true;
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, GUARDED, 0));
    EXPECT_EQ_INT(C, eos_fsm_state(&f));
}

TEST(illegal_events_leave_the_state_alone)
{
    eos_fsm_t f;
    ctx_t c;
    start(&f, &c);
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_fsm_dispatch(&f, NOPE, 0));
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, GO, 0));
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, eos_fsm_dispatch(&f, SELF, 0)); /* legal only in A */
    EXPECT_EQ_INT(B, eos_fsm_state(&f));
    EXPECT_EQ_UINT(2, eos_fsm_unhandled_count(&f));
    EXPECT_EQ_STR("?a!B?", c.log);
    f.unhandled = UINT32_MAX;
    (void)eos_fsm_dispatch(&f, NOPE, 0);
    EXPECT_EQ_UINT(UINT32_MAX, eos_fsm_unhandled_count(&f));
}

TEST(posted_events_run_in_order_after_the_current_one)
{
    eos_fsm_t f;
    ctx_t c;
    start(&f, &c);
    c.post_on_action[0] = GO;    /* B -> C */
    c.post_on_action[1] = NOPE;  /* unhandled: only visible through hook and counter */
    c.post_on_action[2] = RESET; /* C -> A */
    c.n_post_on_action = 3;
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, GO, 0));
    EXPECT_EQ_STR("a!Bb!?A", c.log);
    EXPECT_EQ_UINT(100, c.seen_data); /* data travelled with the first posted event */
    EXPECT_EQ_INT(A, eos_fsm_state(&f));
    EXPECT_EQ_UINT(1, eos_fsm_unhandled_count(&f));
}

TEST(full_queue_refuses_and_counts)
{
    eos_fsm_t f;
    ctx_t c;
    start(&f, &c);
    for (size_t i = 0; i < EOS_FSM_QUEUE_CAPACITY + 1u; i++) {
        c.post_on_action[i] = NOPE;
    }
    c.n_post_on_action = EOS_FSM_QUEUE_CAPACITY + 1u;
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, CHAIN, 0));
    EXPECT_EQ_INT(EOS_OK, c.post_result[EOS_FSM_QUEUE_CAPACITY - 1]);
    EXPECT_EQ_INT(EOS_ERR_FULL, c.post_result[EOS_FSM_QUEUE_CAPACITY]);
    EXPECT_EQ_UINT(1, eos_fsm_dropped_count(&f));
    EXPECT_EQ_UINT(EOS_FSM_QUEUE_CAPACITY, eos_fsm_unhandled_count(&f));
}

static void post_again(eos_fsm_t *f, void *c) { (void)c; (void)eos_fsm_post(f, 0, 0); }

TEST(event_cycle_stops_with_overflow)
{
    eos_fsm_t f;
    ctx_t c;
    start(&f, &c);
    c.post_forever = 1;
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_fsm_dispatch(&f, TOUCH, 0));
    EXPECT_EQ_UINT(1, eos_fsm_dropped_count(&f));
    EXPECT_EQ_UINT(1u + EOS_FSM_MAX_FOLLOWUPS, strlen(c.log));
    c.post_forever = 0; /* the machine stays usable */
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, GO, 0));
    EXPECT_EQ_INT(B, eos_fsm_state(&f));

    /* The same cycle started by an entry action is reported by eos_fsm_start(). */
    static const eos_fsm_state_actions_t loop_actions[1] = {{post_again, NULL}};
    static const eos_fsm_transition_t loop_rows[] = {{0, 0, 0, NULL, NULL}};
    const eos_fsm_def_t loop = {.transitions = loop_rows, .num_transitions = 1,
                                .state_actions = loop_actions, .num_states = 1, .num_events = 1};
    EXPECT_EQ_INT(EOS_OK, eos_fsm_init(&f, &loop, NULL));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_fsm_start(&f));
    EXPECT_EQ_INT(0, eos_fsm_state(&f));
}

typedef struct {
    bool hit[NROWS];
    eos_fsm_state_t from, to;
    unsigned calls;
} coverage_t;

static void cover(void *vc, const eos_fsm_t *f, eos_fsm_state_t from, eos_fsm_event_t ev,
                  eos_fsm_state_t to, size_t row)
{
    coverage_t *cov = vc;
    (void)f;
    (void)ev;
    cov->hit[row] = true;
    cov->from = from;
    cov->to = to;
    cov->calls++;
}

TEST(trace_reports_every_row)
{
    /* A walk that visits all rows; a new row without a step here fails the loop below. */
    static const eos_fsm_event_t walk[] = {SELF, TOUCH, CHAIN, GUARDED, GO,
                                           GUARDED, GO, GO, GO, RESET};
    eos_fsm_t f;
    ctx_t c;
    coverage_t cov = {0};
    start(&f, &c);
    EXPECT_EQ_INT(EOS_OK, eos_fsm_set_trace(&f, cover, &cov));
    for (size_t i = 0; i < sizeof(walk) / sizeof(walk[0]); i++) {
        c.allow = (i == 3);
        EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, walk[i], 0));
    }
    for (size_t i = 0; i < NROWS; i++) {
        EXPECT_TRUE(cov.hit[i]);
    }
    EXPECT_EQ_UINT(10, cov.calls);
    EXPECT_EQ_INT(B, cov.from);
    EXPECT_EQ_INT(A, cov.to);
    (void)eos_fsm_dispatch(&f, NOPE, 0);
    EXPECT_EQ_UINT(10, cov.calls); /* unhandled events are not traced */
    EXPECT_EQ_INT(EOS_OK, eos_fsm_set_trace(&f, NULL, NULL));
    EXPECT_EQ_INT(EOS_OK, eos_fsm_dispatch(&f, GO, 0));
    EXPECT_EQ_UINT(10, cov.calls);
}

TEST(reinit_resets_everything)
{
    eos_fsm_t f;
    ctx_t c;
    start(&f, &c);
    (void)eos_fsm_dispatch(&f, GO, 0);
    (void)eos_fsm_dispatch(&f, NOPE, 0);
    EXPECT_EQ_INT(EOS_OK, eos_fsm_init(&f, &def, &c));
    EXPECT_EQ_INT(A, eos_fsm_state(&f));
    EXPECT_EQ_UINT(0, eos_fsm_unhandled_count(&f));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_fsm_dispatch(&f, GO, 0));
}

static uint32_t next_random(uint32_t *s) /* xorshift32: deterministic on every host */
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

static bool bit0(const void *c, eos_fsm_event_t e, uintptr_t d) { (void)c; (void)e; return d & 1u; }
static bool bit1(const void *c, eos_fsm_event_t e, uintptr_t d) { (void)c; (void)e; return d & 2u; }

TEST(random_tables_match_a_lookup_model)
{
    enum { S = 5, E = 4, R = 12 };
    static const eos_fsm_guard_fn guards[3] = {NULL, bit0, bit1};
    uint32_t seed = 0x1234ABCDu;

    for (int table = 0; table < 300; table++) {
        eos_fsm_transition_t t[R];
        /* Model: next state for every (state, event, guard bits), built from the last row to
         * the first so that earlier rows overwrite later ones. -1 means unhandled. */
        int model[S][E][4];
        for (int i = 0; i < R; i++) {
            uint32_t from = next_random(&seed) % (S + 1);
            uint32_t next = next_random(&seed) % (S + 1);
            t[i] = (eos_fsm_transition_t){
                .from = (from == S) ? EOS_FSM_ANY : (eos_fsm_state_t)from,
                .event = (eos_fsm_event_t)(next_random(&seed) % E),
                .next = (next == S) ? EOS_FSM_STAY : (eos_fsm_state_t)next,
                .guard = guards[next_random(&seed) % 3],
            };
        }
        for (int s = 0; s < S; s++) {
            for (int e = 0; e < E; e++) {
                for (int g = 0; g < 4; g++) {
                    model[s][e][g] = -1;
                    for (int i = R - 1; i >= 0; i--) {
                        bool open = t[i].guard == NULL || t[i].guard(NULL, 0, (uintptr_t)g);
                        if ((t[i].from == s || t[i].from == EOS_FSM_ANY) && t[i].event == e && open) {
                            model[s][e][g] = (t[i].next == EOS_FSM_STAY) ? s : t[i].next;
                        }
                    }
                }
            }
        }
        const eos_fsm_def_t d = {.transitions = t, .num_transitions = R,
                                 .num_states = S, .num_events = E};
        eos_fsm_t f;
        int state = 0;
        ASSERT_EQ_INT(EOS_OK, eos_fsm_init(&f, &d, NULL));
        ASSERT_EQ_INT(EOS_OK, eos_fsm_start(&f));
        for (int step = 0; step < 100; step++) {
            eos_fsm_event_t e = (eos_fsm_event_t)(next_random(&seed) % E);
            uintptr_t g = next_random(&seed) % 4;
            int want = model[state][e][g];
            ASSERT_EQ_INT(want < 0 ? EOS_ERR_NOT_FOUND : EOS_OK, eos_fsm_dispatch(&f, e, g));
            state = (want < 0) ? state : want;
            ASSERT_EQ_INT(state, eos_fsm_state(&f));
        }
    }
}

int main(void)
{
    RUN_TEST(validate_rejects_bad_definitions);
    RUN_TEST(largest_state_and_event_numbers_work);
    RUN_TEST(failed_init_leaves_instance_unusable);
    RUN_TEST(null_instance_is_harmless);
    RUN_TEST(lifecycle_and_accessors);
    RUN_TEST(external_self_and_internal_transitions_differ);
    RUN_TEST(guard_and_row_order_select_the_transition);
    RUN_TEST(illegal_events_leave_the_state_alone);
    RUN_TEST(posted_events_run_in_order_after_the_current_one);
    RUN_TEST(full_queue_refuses_and_counts);
    RUN_TEST(event_cycle_stops_with_overflow);
    RUN_TEST(trace_reports_every_row);
    RUN_TEST(reinit_resets_everything);
    RUN_TEST(random_tables_match_a_lookup_model);
    return UTEST_REPORT();
}
