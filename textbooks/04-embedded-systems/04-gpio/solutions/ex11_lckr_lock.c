/* Solution to exercise 11: the GPIO configuration lock (LCKR) key sequence, a host MODEL of the
 * hardware's sequence detector, and tests.
 *
 * Sequence (RM0390, GPIO registers, "GPIO port configuration lock register (GPIOx_LCKR)"):
 *     write  LCKK = 1 with the pin mask
 *     write  LCKK = 0 with the same pin mask
 *     write  LCKK = 1 with the same pin mask
 *     read   LCKR
 *     read   LCKR again: LCKK = 1 confirms the lock (this read is optional on silicon)
 * The pin mask must not change during the sequence; any error aborts the lock.
 *
 * The model below is written from that text. It has not been compared with a real chip.
 */
#include <stdbool.h>
#include <stdint.h>

#include "utest.h"

#define LCKK (1u << 16)

/* ---- register access through an interface, so the same function runs on model and target - */
typedef struct {
    void     (*write)(void *ctx, uint32_t value);
    uint32_t (*read)(void *ctx);
    void      *ctx;
} lckr_ops_t;

/**
 * Lock the configuration of the pins in `pins` until the next reset.
 * @return true if the port reports the lock as active.
 * On a target, call with interrupts masked if any interrupt handler writes LCKR of the same
 * port: a foreign write in the middle of the sequence aborts it.
 */
static bool gpio_lock(const lckr_ops_t *lckr, uint16_t pins)
{
    lckr->write(lckr->ctx, LCKK | pins);
    lckr->write(lckr->ctx, pins);
    lckr->write(lckr->ctx, LCKK | pins);
    (void)lckr->read(lckr->ctx);                         /* completes the sequence */
    return (lckr->read(lckr->ctx) & LCKK) != 0u;         /* confirms it */
}

/* ---- model of the sequence detector --------------------------------------------------------- */
typedef struct {
    int      step;       /* 0 idle, 1 after W1, 2 after W0, 3 after second W1 (waiting for a read) */
    uint16_t pins;       /* mask used in the sequence so far */
    uint16_t lck;        /* LCK[15:0] as last written */
    bool     locked;     /* LCKK */
} lckr_model_t;

static void model_write(void *ctx, uint32_t value)
{
    lckr_model_t *m = ctx;
    if (m->locked) {
        return;                                          /* frozen until reset */
    }
    const bool key = (value & LCKK) != 0u;
    const uint16_t pins = (uint16_t)(value & 0xFFFFu);
    m->lck = pins;
    if (m->step == 0 && key) {
        m->step = 1;
        m->pins = pins;
    } else if (m->step == 1 && !key && pins == m->pins) {
        m->step = 2;
    } else if (m->step == 2 && key && pins == m->pins) {
        m->step = 3;
    } else {
        /* Wrong key value or changed mask: abort. A write with the key set may start again. */
        m->step = key ? 1 : 0;
        m->pins = pins;
    }
}

static uint32_t model_read(void *ctx)
{
    lckr_model_t *m = ctx;
    if (m->step == 3) {
        m->locked = true;
        m->step = 0;
    } else if (!m->locked) {
        m->step = 0;                                     /* a read anywhere else aborts */
    }
    return (m->locked ? LCKK : 0u) | m->lck;
}

static lckr_ops_t ops_for(lckr_model_t *m)
{
    return (lckr_ops_t){ .write = model_write, .read = model_read, .ctx = m };
}

/* ---- tests ---------------------------------------------------------------------------------- */
TEST(correct_sequence_locks)
{
    lckr_model_t m = { 0 };
    const lckr_ops_t ops = ops_for(&m);
    EXPECT_TRUE(gpio_lock(&ops, 0x6000u));               /* PA13, PA14: the SWD pins */
    EXPECT_TRUE(m.locked);
    EXPECT_EQ_UINT(0x00016000u, model_read(&m));
}

TEST(locked_register_ignores_further_writes)
{
    lckr_model_t m = { 0 };
    const lckr_ops_t ops = ops_for(&m);
    (void)gpio_lock(&ops, 0x0020u);
    model_write(&m, 0x0000FFFFu);
    EXPECT_EQ_UINT(0x00010020u, model_read(&m));
    EXPECT_TRUE(gpio_lock(&ops, 0xFFFFu));               /* reports "locked"... */
    EXPECT_EQ_UINT(0x00010020u, model_read(&m));         /* ...but the mask is still the first one */
}

TEST(changing_the_mask_mid_sequence_aborts)
{
    lckr_model_t m = { 0 };
    model_write(&m, LCKK | 0x0020u);
    model_write(&m, 0x0021u);                            /* different mask */
    model_write(&m, LCKK | 0x0020u);
    (void)model_read(&m);
    EXPECT_FALSE(m.locked);
    EXPECT_EQ_UINT(0u, model_read(&m) & LCKK);
}

TEST(two_writes_are_not_enough)
{
    lckr_model_t m = { 0 };
    model_write(&m, LCKK | 0x0020u);
    model_write(&m, 0x0020u);
    (void)model_read(&m);
    EXPECT_FALSE(m.locked);
}

TEST(a_single_write_of_the_key_bit_does_not_lock)
{
    lckr_model_t m = { 0 };
    model_write(&m, LCKK | 0x0020u);                     /* the classic wrong "lock" */
    EXPECT_EQ_UINT(0u, model_read(&m) & LCKK);
    EXPECT_FALSE(m.locked);
}

TEST(sequence_can_be_retried_after_an_abort)
{
    lckr_model_t m = { 0 };
    const lckr_ops_t ops = ops_for(&m);
    model_write(&m, LCKK | 0x0001u);
    (void)model_read(&m);                                /* abort */
    EXPECT_TRUE(gpio_lock(&ops, 0x0001u));
}

int main(void)
{
    RUN_TEST(correct_sequence_locks);
    RUN_TEST(locked_register_ignores_further_writes);
    RUN_TEST(changing_the_mask_mid_sequence_aborts);
    RUN_TEST(two_writes_are_not_enough);
    RUN_TEST(a_single_write_of_the_key_bit_does_not_lock);
    RUN_TEST(sequence_can_be_retried_after_an_abort);
    return UTEST_REPORT();
}
