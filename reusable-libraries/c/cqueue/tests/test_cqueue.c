/*
 * Unit tests for eos_cqueue.
 *
 * One test assigns to q.front directly. That is deliberate white-box access, used only to start
 * a scenario with the front slot at a chosen place.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eos/compiler.h"
#include "eos/cqueue.h"
#include "utest.h"

/* A typical element: a struct with padding between the members on most ABIs. */
typedef struct {
    uint8_t kind;
    uint32_t value;
} item_t;

static item_t make_item(uint32_t value)
{
    item_t item;

    memset(&item, 0, sizeof item); /* define the padding bytes so memcmp-style checks are valid */
    item.kind = (uint8_t)(value & 0xFFu);
    item.value = value;
    return item;
}

static eos_status_t push_value(eos_cqueue_t *q, uint32_t value)
{
    item_t item = make_item(value);

    return eos_cqueue_push(q, &item);
}

static eos_status_t push_front_value(eos_cqueue_t *q, uint32_t value)
{
    item_t item = make_item(value);

    return eos_cqueue_push_front(q, &item);
}

/* Pop one element and check that it carries `value`. */
static void expect_pop(eos_cqueue_t *q, uint32_t value)
{
    item_t out = make_item(0xDEADu);

    EXPECT_EQ_INT(EOS_OK, eos_cqueue_pop(q, &out));
    EXPECT_EQ_UINT(value, out.value);
    EXPECT_EQ_UINT(value & 0xFFu, out.kind);
}

/* ---- init --------------------------------------------------------------------------------- */

TEST(init_rejects_bad_arguments)
{
    eos_cqueue_t q;
    item_t storage[4];

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_init(NULL, storage, sizeof storage[0], 4u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_init(&q, NULL, sizeof storage[0], 4u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_init(&q, storage, 0u, 4u));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_init(&q, storage, sizeof storage[0], 0u));
}

TEST(init_rejects_a_size_that_overflows)
{
    eos_cqueue_t q;
    uint8_t storage[1];
    const size_t half = (SIZE_MAX / 2u) + 1u;

    /* element_size * capacity would wrap to 0 or to a small number */
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_cqueue_init(&q, storage, half, 2u));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_cqueue_init(&q, storage, 2u, half));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_cqueue_init(&q, storage, SIZE_MAX, SIZE_MAX));
    /* The largest product that still fits is accepted (init does not touch the storage). */
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, 1u, SIZE_MAX));
    EXPECT_EQ_UINT(SIZE_MAX, eos_cqueue_capacity(&q));
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, SIZE_MAX, 1u));
    EXPECT_EQ_UINT(SIZE_MAX, eos_cqueue_element_size(&q));
}

TEST(starts_empty)
{
    eos_cqueue_t q;
    item_t storage[5];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 5u));
    EXPECT_EQ_UINT(0u, eos_cqueue_count(&q));
    EXPECT_EQ_UINT(5u, eos_cqueue_capacity(&q));
    EXPECT_EQ_UINT(sizeof(item_t), eos_cqueue_element_size(&q));
    EXPECT_TRUE(eos_cqueue_is_empty(&q));
    EXPECT_FALSE(eos_cqueue_is_full(&q));
}

/* ---- NULL and uninitialised control blocks ------------------------------------------------ */

static bool count_visits(const void *element, size_t index, void *context)
{
    EOS_UNUSED(element);
    EOS_UNUSED(index);
    (*(unsigned *)context)++;
    return true;
}

static void expect_every_call_refuses(eos_cqueue_t *q)
{
    item_t item = make_item(7u);
    unsigned visits = 0u;

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_clear(q));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_set_overwrite(q, true));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_push(q, &item));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_push_front(q, &item));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_pop(q, &item));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_discard(q));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_peek(q, &item));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_peek_at(q, 0u, &item));
    EXPECT_EQ_UINT(0u, eos_cqueue_foreach(q, count_visits, &visits));
    EXPECT_EQ_UINT(0u, visits);
    EXPECT_EQ_UINT(0u, eos_cqueue_count(q));
    EXPECT_EQ_UINT(0u, eos_cqueue_capacity(q));
    EXPECT_EQ_UINT(0u, eos_cqueue_element_size(q));
    EXPECT_TRUE(eos_cqueue_is_empty(q));
    EXPECT_TRUE(eos_cqueue_is_full(q));
    EXPECT_EQ_UINT(7u, item.value); /* no refused call wrote to the output */
}

TEST(null_control_block_is_refused_everywhere)
{
    expect_every_call_refuses(NULL);
}

/* Static storage is zero-filled: what code sees if it uses a queue before initialising it. */
static eos_cqueue_t never_initialised;

TEST(zero_filled_control_block_is_refused_everywhere)
{
    expect_every_call_refuses(&never_initialised);
}

TEST(null_element_pointers_are_refused)
{
    eos_cqueue_t q;
    item_t storage[4];
    unsigned visits = 0u;

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 4u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 1u));

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_push(&q, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_push_front(&q, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_pop(&q, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_peek(&q, NULL));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cqueue_peek_at(&q, 0u, NULL));
    EXPECT_EQ_UINT(0u, eos_cqueue_foreach(&q, NULL, &visits));
    EXPECT_EQ_UINT(1u, eos_cqueue_count(&q)); /* nothing changed */
}

/* ---- push / pop --------------------------------------------------------------------------- */

TEST(push_pop_is_fifo)
{
    eos_cqueue_t q;
    item_t storage[4];
    item_t out = make_item(0xAAu);

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 4u));
    for (uint32_t v = 1u; v <= 4u; v++) {
        EXPECT_EQ_INT(EOS_OK, push_value(&q, v * 1000u));
        EXPECT_EQ_UINT(v, eos_cqueue_count(&q));
    }
    EXPECT_TRUE(eos_cqueue_is_full(&q));
    EXPECT_EQ_INT(EOS_ERR_FULL, push_value(&q, 5000u));
    EXPECT_EQ_UINT(4u, eos_cqueue_count(&q));

    for (uint32_t v = 1u; v <= 4u; v++) {
        expect_pop(&q, v * 1000u);
    }
    EXPECT_TRUE(eos_cqueue_is_empty(&q));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_cqueue_pop(&q, &out));
    EXPECT_EQ_UINT(0xAAu, out.value); /* untouched on error */
}

TEST(elements_are_copied_not_referenced)
{
    eos_cqueue_t q;
    item_t storage[2];
    item_t item = make_item(11u);

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 2u));
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_push(&q, &item));
    item.value = 99u; /* changing the caller's variable must not change the queued copy */
    expect_pop(&q, 11u);
}

TEST(capacity_one_works)
{
    eos_cqueue_t q;
    item_t storage[1];
    item_t out;

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 1u));
    for (uint32_t v = 0u; v < 5u; v++) {
        EXPECT_EQ_INT(EOS_OK, push_value(&q, v));
        EXPECT_TRUE(eos_cqueue_is_full(&q));
        EXPECT_EQ_INT(EOS_ERR_FULL, push_value(&q, 77u));
        EXPECT_EQ_INT(EOS_ERR_FULL, push_front_value(&q, 78u));
        expect_pop(&q, v);
        EXPECT_TRUE(eos_cqueue_is_empty(&q));
    }
    /* push_front into the only slot */
    EXPECT_EQ_INT(EOS_OK, push_front_value(&q, 5u));
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_peek(&q, &out));
    EXPECT_EQ_UINT(5u, out.value);
    expect_pop(&q, 5u);
}

TEST(wraps_around_a_capacity_that_is_not_a_power_of_two)
{
    eos_cqueue_t q;
    item_t storage[5];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 5u));
    /* Keep 3 elements in flight so the front slot walks around the 5 slots many times. */
    for (uint32_t v = 0u; v < 3u; v++) {
        ASSERT_EQ_INT(EOS_OK, push_value(&q, v));
    }
    for (uint32_t v = 3u; v < 500u; v++) {
        ASSERT_EQ_INT(EOS_OK, push_value(&q, v));
        expect_pop(&q, v - 3u);
    }
    EXPECT_EQ_UINT(3u, eos_cqueue_count(&q));
}

TEST(byte_sized_and_odd_sized_elements)
{
    eos_cqueue_t q;
    uint8_t bytes[3];
    uint8_t triples[4][3];
    uint8_t one = 0u;
    uint8_t in3[3] = {1u, 2u, 3u};
    uint8_t out3[3] = {0u, 0u, 0u};

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, bytes, 1u, sizeof bytes));
    one = 0x11u;
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_push(&q, &one));
    one = 0x22u;
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_push(&q, &one));
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_pop(&q, &one));
    EXPECT_EQ_UINT(0x11u, one);

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, triples, 3u, 4u));
    for (unsigned i = 0u; i < 4u; i++) {
        in3[0] = (uint8_t)(i * 3u);
        in3[1] = (uint8_t)(i * 3u + 1u);
        in3[2] = (uint8_t)(i * 3u + 2u);
        EXPECT_EQ_INT(EOS_OK, eos_cqueue_push(&q, in3));
    }
    for (unsigned i = 0u; i < 4u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_cqueue_pop(&q, out3));
        EXPECT_EQ_UINT(i * 3u, out3[0]);
        EXPECT_EQ_UINT(i * 3u + 2u, out3[2]);
    }
}

/* ---- peek / peek_at / discard / clear ----------------------------------------------------- */

TEST(peek_does_not_remove)
{
    eos_cqueue_t q;
    item_t storage[3];
    item_t out = make_item(0xBBu);

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 3u));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_cqueue_peek(&q, &out));
    EXPECT_EQ_UINT(0xBBu, out.value);

    ASSERT_EQ_INT(EOS_OK, push_value(&q, 10u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 20u));
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_peek(&q, &out));
    EXPECT_EQ_UINT(10u, out.value);
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_peek(&q, &out));
    EXPECT_EQ_UINT(10u, out.value);
    EXPECT_EQ_UINT(2u, eos_cqueue_count(&q));
}

TEST(peek_at_indexes_from_the_oldest)
{
    eos_cqueue_t q;
    item_t storage[4];
    item_t out = make_item(0xCCu);

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 4u));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cqueue_peek_at(&q, 0u, &out)); /* empty: no valid index */

    /* Make the contents wrap: occupy slots 2,3,0,1 with 30,40,50,60. */
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 10u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 20u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 30u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 40u));
    expect_pop(&q, 10u);
    expect_pop(&q, 20u);
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 50u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 60u));

    for (size_t i = 0u; i < 4u; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_cqueue_peek_at(&q, i, &out));
        EXPECT_EQ_UINT(30u + 10u * i, out.value);
    }
    out.value = 0xCCu;
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cqueue_peek_at(&q, 4u, &out));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cqueue_peek_at(&q, SIZE_MAX, &out));
    EXPECT_EQ_UINT(0xCCu, out.value);
    EXPECT_EQ_UINT(4u, eos_cqueue_count(&q));
}

TEST(discard_removes_without_copying)
{
    eos_cqueue_t q;
    item_t storage[3];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 3u));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_cqueue_discard(&q));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 1u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 2u));
    EXPECT_EQ_INT(EOS_OK, eos_cqueue_discard(&q));
    expect_pop(&q, 2u);
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_cqueue_discard(&q));
}

TEST(clear_empties_and_keeps_the_mode)
{
    eos_cqueue_t q;
    item_t storage[2];
    item_t out;

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 2u));
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_set_overwrite(&q, true));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 1u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 2u));

    EXPECT_EQ_INT(EOS_OK, eos_cqueue_clear(&q));
    EXPECT_TRUE(eos_cqueue_is_empty(&q));
    EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_cqueue_pop(&q, &out));

    /* Overwrite mode survived: a third push into two slots succeeds. */
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 3u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 4u));
    EXPECT_EQ_INT(EOS_OK, push_value(&q, 5u));
    expect_pop(&q, 4u);
    expect_pop(&q, 5u);
}

/* ---- push_front --------------------------------------------------------------------------- */

TEST(push_front_overtakes_the_queue)
{
    eos_cqueue_t q;
    item_t storage[4];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 4u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 1u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 2u));

    /* The front slot is 0, so this must wrap backwards to the last slot. */
    EXPECT_EQ_INT(EOS_OK, push_front_value(&q, 100u));
    EXPECT_EQ_UINT(3u, eos_cqueue_count(&q));
    EXPECT_EQ_UINT(100u, storage[3].value);

    expect_pop(&q, 100u);
    expect_pop(&q, 1u);
    expect_pop(&q, 2u);
}

TEST(push_front_on_empty_and_in_reverse_order)
{
    eos_cqueue_t q;
    item_t storage[3];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 3u));
    EXPECT_EQ_INT(EOS_OK, push_front_value(&q, 1u));
    EXPECT_EQ_INT(EOS_OK, push_front_value(&q, 2u));
    EXPECT_EQ_INT(EOS_OK, push_front_value(&q, 3u));
    EXPECT_EQ_INT(EOS_ERR_FULL, push_front_value(&q, 4u));

    expect_pop(&q, 3u); /* last pushed to the front comes out first */
    expect_pop(&q, 2u);
    expect_pop(&q, 1u);
}

TEST(push_front_when_front_is_in_the_middle)
{
    eos_cqueue_t q;
    item_t storage[4];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 4u));
    q.front = 2u; /* white-box: start with the (empty) queue positioned at slot 2 */
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 5u));
    EXPECT_EQ_INT(EOS_OK, push_front_value(&q, 4u));
    EXPECT_EQ_UINT(4u, storage[1].value);
    expect_pop(&q, 4u);
    expect_pop(&q, 5u);
}

/* ---- overwrite-oldest mode ---------------------------------------------------------------- */

TEST(overwrite_push_keeps_the_newest)
{
    eos_cqueue_t q;
    item_t storage[3];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 3u));
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_set_overwrite(&q, true));
    for (uint32_t v = 1u; v <= 10u; v++) {
        EXPECT_EQ_INT(EOS_OK, push_value(&q, v));
    }
    EXPECT_EQ_UINT(3u, eos_cqueue_count(&q));
    EXPECT_TRUE(eos_cqueue_is_full(&q));
    expect_pop(&q, 8u);
    expect_pop(&q, 9u);
    expect_pop(&q, 10u);
}

TEST(overwrite_push_front_replaces_the_oldest)
{
    eos_cqueue_t q;
    item_t storage[3];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 3u));
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_set_overwrite(&q, true));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 1u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 2u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 3u));

    EXPECT_EQ_INT(EOS_OK, push_front_value(&q, 100u)); /* 1 is sacrificed, not 3 */
    EXPECT_EQ_UINT(3u, eos_cqueue_count(&q));
    expect_pop(&q, 100u);
    expect_pop(&q, 2u);
    expect_pop(&q, 3u);
}

TEST(overwrite_can_be_switched_off_again)
{
    eos_cqueue_t q;
    item_t storage[1];

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 1u));
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_set_overwrite(&q, true));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 1u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 2u)); /* capacity 1: replaces the only element */
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_set_overwrite(&q, false));
    EXPECT_EQ_INT(EOS_ERR_FULL, push_value(&q, 3u));
    expect_pop(&q, 2u);
}

/* ---- foreach ------------------------------------------------------------------------------ */

struct visit_log {
    uint32_t values[8];
    size_t indexes[8];
    size_t calls;
    size_t stop_after; /* return false on this call number (1-based); 0 = never stop */
};

static bool record_visit(const void *element, size_t index, void *context)
{
    struct visit_log *log = context;
    const item_t *item = element; /* storage is an item_t array, so the pointer is aligned */

    log->values[log->calls] = item->value;
    log->indexes[log->calls] = index;
    log->calls++;
    return log->calls != log->stop_after;
}

TEST(foreach_visits_oldest_first_across_the_wrap)
{
    eos_cqueue_t q;
    item_t storage[4];
    struct visit_log log;

    memset(&log, 0, sizeof log);
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 4u));
    EXPECT_EQ_UINT(0u, eos_cqueue_foreach(&q, record_visit, &log)); /* empty: no calls */
    EXPECT_EQ_UINT(0u, log.calls);

    for (uint32_t v = 1u; v <= 4u; v++) {
        ASSERT_EQ_INT(EOS_OK, push_value(&q, v));
    }
    expect_pop(&q, 1u);
    expect_pop(&q, 2u);
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 5u)); /* contents 3,4,5 in slots 2,3,0 */

    EXPECT_EQ_UINT(3u, eos_cqueue_foreach(&q, record_visit, &log));
    ASSERT_EQ_UINT(3u, log.calls);
    for (size_t i = 0u; i < 3u; i++) {
        EXPECT_EQ_UINT(3u + i, log.values[i]);
        EXPECT_EQ_UINT(i, log.indexes[i]);
    }
    EXPECT_EQ_UINT(3u, eos_cqueue_count(&q)); /* iteration does not consume */
}

TEST(foreach_stops_when_the_callback_says_so)
{
    eos_cqueue_t q;
    item_t storage[4];
    struct visit_log log;

    memset(&log, 0, sizeof log);
    log.stop_after = 2u;
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 4u));
    for (uint32_t v = 1u; v <= 4u; v++) {
        ASSERT_EQ_INT(EOS_OK, push_value(&q, v));
    }
    EXPECT_EQ_UINT(2u, eos_cqueue_foreach(&q, record_visit, &log));
    EXPECT_EQ_UINT(2u, log.calls);
}

TEST(foreach_accepts_a_null_context)
{
    eos_cqueue_t q;
    item_t storage[2];
    unsigned visits = 0u;

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], 2u));
    ASSERT_EQ_INT(EOS_OK, push_value(&q, 1u));
    EXPECT_EQ_UINT(1u, eos_cqueue_foreach(&q, count_visits, &visits));
    EXPECT_EQ_UINT(1u, visits);
}

/* ---- randomized comparison against a model ------------------------------------------------ */

/*
 * The model is a flat array with the oldest element at index 0, shifted with memmove on every
 * insertion at the front and every removal. It shares no logic with the circular queue.
 */
#define MODEL_MAX 16u

struct model {
    item_t items[MODEL_MAX];
    size_t count;
    size_t capacity;
    bool overwrite;
};

static void model_remove_front(struct model *m)
{
    memmove(&m->items[0], &m->items[1], (m->count - 1u) * sizeof m->items[0]);
    m->count--;
}

static eos_status_t model_push(struct model *m, item_t item)
{
    if (m->count == m->capacity) {
        if (!m->overwrite) {
            return EOS_ERR_FULL;
        }
        model_remove_front(m);
    }
    m->items[m->count++] = item;
    return EOS_OK;
}

static eos_status_t model_push_front(struct model *m, item_t item)
{
    if (m->count == m->capacity) {
        if (!m->overwrite) {
            return EOS_ERR_FULL;
        }
        m->items[0] = item;
        return EOS_OK;
    }
    memmove(&m->items[1], &m->items[0], m->count * sizeof m->items[0]);
    m->items[0] = item;
    m->count++;
    return EOS_OK;
}

static uint32_t rng_state;

static uint32_t rng_next(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static void check_same_content(const eos_cqueue_t *q, const struct model *m)
{
    struct visit_log log;
    item_t out;

    EXPECT_EQ_UINT(m->count, eos_cqueue_count(q));
    EXPECT_TRUE(eos_cqueue_is_empty(q) == (m->count == 0u));
    EXPECT_TRUE(eos_cqueue_is_full(q) == (m->count == m->capacity));
    for (size_t i = 0u; i < m->count; i++) {
        EXPECT_EQ_INT(EOS_OK, eos_cqueue_peek_at(q, i, &out));
        EXPECT_EQ_UINT(m->items[i].value, out.value);
    }
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cqueue_peek_at(q, m->count, &out));

    if (m->count <= EOS_ARRAY_LEN(log.values)) { /* the log holds 8 entries */
        memset(&log, 0, sizeof log);
        EXPECT_EQ_UINT(m->count, eos_cqueue_foreach(q, record_visit, &log));
        for (size_t i = 0u; i < log.calls; i++) {
            EXPECT_EQ_UINT(m->items[i].value, log.values[i]);
        }
    }
}

static void random_step(eos_cqueue_t *q, struct model *m)
{
    item_t item = make_item(rng_next());
    item_t out = make_item(0u);

    switch (rng_next() % 6u) {
    case 0u:
    case 1u: /* push twice as often as pop, so the queue is often full */
        EXPECT_EQ_INT(model_push(m, item), eos_cqueue_push(q, &item));
        break;
    case 2u:
        EXPECT_EQ_INT(model_push_front(m, item), eos_cqueue_push_front(q, &item));
        break;
    case 3u:
        if (m->count == 0u) {
            EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_cqueue_pop(q, &out));
        } else {
            EXPECT_EQ_INT(EOS_OK, eos_cqueue_pop(q, &out));
            EXPECT_EQ_UINT(m->items[0].value, out.value);
            model_remove_front(m);
        }
        break;
    case 4u:
        if (m->count == 0u) {
            EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_cqueue_peek(q, &out));
            EXPECT_EQ_INT(EOS_ERR_EMPTY, eos_cqueue_discard(q));
        } else {
            EXPECT_EQ_INT(EOS_OK, eos_cqueue_peek(q, &out));
            EXPECT_EQ_UINT(m->items[0].value, out.value);
            EXPECT_EQ_INT(EOS_OK, eos_cqueue_discard(q));
            model_remove_front(m);
        }
        break;
    default: /* drain a few, so the queue is also often empty */
        for (unsigned i = 0u; (i < 3u) && (m->count > 0u); i++) {
            EXPECT_EQ_INT(EOS_OK, eos_cqueue_pop(q, &out));
            EXPECT_EQ_UINT(m->items[0].value, out.value);
            model_remove_front(m);
        }
        break;
    }
}

static void run_random_scenario(size_t capacity, bool overwrite, uint32_t seed)
{
    eos_cqueue_t q;
    item_t storage[MODEL_MAX];
    struct model m;

    memset(&m, 0, sizeof m);
    m.capacity = capacity;
    m.overwrite = overwrite;
    rng_state = seed;

    ASSERT_EQ_INT(EOS_OK, eos_cqueue_init(&q, storage, sizeof storage[0], capacity));
    ASSERT_EQ_INT(EOS_OK, eos_cqueue_set_overwrite(&q, overwrite));

    for (unsigned step = 0u; step < 20000u; step++) {
        random_step(&q, &m);
        check_same_content(&q, &m);
        if (utest_g.failures != utest_g.failures_before) {
            return; /* one broken step is enough; do not print 20000 follow-on failures */
        }
    }
}

TEST(random_operations_match_the_model)
{
    static const size_t capacities[] = {1u, 2u, 3u, 7u, 16u};

    for (size_t i = 0u; i < EOS_ARRAY_LEN(capacities); i++) {
        uint32_t seed = 0xBADC0DE1u + (uint32_t)i;
        run_random_scenario(capacities[i], false, seed);
        run_random_scenario(capacities[i], true, seed + 100u);
    }
}

int main(void)
{
    RUN_TEST(init_rejects_bad_arguments);
    RUN_TEST(init_rejects_a_size_that_overflows);
    RUN_TEST(starts_empty);
    RUN_TEST(null_control_block_is_refused_everywhere);
    RUN_TEST(zero_filled_control_block_is_refused_everywhere);
    RUN_TEST(null_element_pointers_are_refused);
    RUN_TEST(push_pop_is_fifo);
    RUN_TEST(elements_are_copied_not_referenced);
    RUN_TEST(capacity_one_works);
    RUN_TEST(wraps_around_a_capacity_that_is_not_a_power_of_two);
    RUN_TEST(byte_sized_and_odd_sized_elements);
    RUN_TEST(peek_does_not_remove);
    RUN_TEST(peek_at_indexes_from_the_oldest);
    RUN_TEST(discard_removes_without_copying);
    RUN_TEST(clear_empties_and_keeps_the_mode);
    RUN_TEST(push_front_overtakes_the_queue);
    RUN_TEST(push_front_on_empty_and_in_reverse_order);
    RUN_TEST(push_front_when_front_is_in_the_middle);
    RUN_TEST(overwrite_push_keeps_the_newest);
    RUN_TEST(overwrite_push_front_replaces_the_oldest);
    RUN_TEST(overwrite_can_be_switched_off_again);
    RUN_TEST(foreach_visits_oldest_first_across_the_wrap);
    RUN_TEST(foreach_stops_when_the_callback_says_so);
    RUN_TEST(foreach_accepts_a_null_context);
    RUN_TEST(random_operations_match_the_model);
    return UTEST_REPORT();
}
