/* ex07_locked_modify.c -- solution to exercise 7: a read-modify-write protected by an
 * injected interrupt lock, with a host test that proves the ordering.
 *
 * On a Cortex-M target the two functions of `struct irq_lock` would be
 *     save_and_disable: read PRIMASK, then mask interrupts (CMSIS __get_PRIMASK, __disable_irq)
 *     restore:          write the saved value back       (CMSIS __set_PRIMASK)
 * Restoring the SAVED state, instead of unconditionally enabling, is what makes the helper
 * safe to call from code that already runs with interrupts masked.
 */
#include <stdbool.h>
#include <stdint.h>

#include "utest.h"

struct irq_lock {
    uint32_t (*save_and_disable)(void);
    void (*restore)(uint32_t saved);
};

/* The register access seam, so the test can see reads and writes. */
struct bus {
    uint32_t (*read)(const volatile uint32_t *reg);
    void (*write)(volatile uint32_t *reg, uint32_t value);
};

static void reg_modify_locked(const struct irq_lock *lock, const struct bus *bus,
                              volatile uint32_t *reg, uint32_t clear_mask, uint32_t set_mask)
{
    uint32_t saved = lock->save_and_disable();
    uint32_t value = bus->read(reg);

    bus->write(reg, (value & ~clear_mask) | set_mask);
    lock->restore(saved);
}

/* ---- host model: one interrupt-enable flag, one pending interrupt, an event log --------- */
static bool g_irq_enabled;         /* models PRIMASK == 0 */
static bool g_irq_pending;         /* an interrupt request waiting to be taken */
static volatile uint32_t g_reg;    /* the shared register */
static char g_log[32];
static unsigned g_log_len;

static void log_event(char c)
{
    if (g_log_len + 1u < sizeof g_log) {
        g_log[g_log_len++] = c;
        g_log[g_log_len] = '\0';
    }
}

/* The interrupt handler: its own (correct) read-modify-write of the same register. */
static void isr(void)
{
    log_event('I');
    g_reg |= 0x20u;
}

/* An interrupt is taken as soon as it is pending and interrupts are enabled. */
static void take_interrupt_if_possible(void)
{
    if (g_irq_pending && g_irq_enabled) {
        g_irq_pending = false;
        isr();
    }
}

static uint32_t fake_save_and_disable(void)
{
    uint32_t saved = g_irq_enabled ? 1u : 0u;
    g_irq_enabled = false;
    log_event('L');
    return saved;
}

static void fake_restore(uint32_t saved)
{
    log_event('U');
    g_irq_enabled = (saved != 0u);
    take_interrupt_if_possible();
}

static uint32_t no_lock_save(void)
{
    return 0u;
}

static void no_lock_restore(uint32_t saved)
{
    (void)saved;
}

static uint32_t fake_read(const volatile uint32_t *reg)
{
    uint32_t value = *reg;
    log_event('R');
    g_irq_pending = true;         /* worst case: the request arrives right after the read */
    take_interrupt_if_possible();
    return value;
}

static void fake_write(volatile uint32_t *reg, uint32_t value)
{
    log_event('W');
    *reg = value;
}

static const struct bus fake_bus = { fake_read, fake_write };
static const struct irq_lock fake_lock = { fake_save_and_disable, fake_restore };
static const struct irq_lock no_lock = { no_lock_save, no_lock_restore };

static void setup(bool irq_enabled)
{
    g_irq_enabled = irq_enabled;
    g_irq_pending = false;
    g_reg = 0x2008u;
    g_log_len = 0u;
    g_log[0] = '\0';
}

TEST(without_a_lock_the_interrupts_update_is_lost)
{
    setup(true);
    reg_modify_locked(&no_lock, &fake_bus, &g_reg, 0u, 0x40u);
    EXPECT_EQ_STR("RIW", g_log);       /* the ISR ran between read and write */
    EXPECT_EQ_UINT(0x2048u, g_reg);    /* 0x20 from the ISR is gone */
}

TEST(with_the_lock_the_interrupt_is_deferred_until_after_the_write)
{
    setup(true);
    reg_modify_locked(&fake_lock, &fake_bus, &g_reg, 0u, 0x40u);
    EXPECT_EQ_STR("LRWUI", g_log);
    EXPECT_EQ_UINT(0x2068u, g_reg);    /* both updates survive */
    EXPECT_TRUE(g_irq_enabled);
}

TEST(a_caller_that_already_masked_interrupts_stays_masked)
{
    setup(false);
    reg_modify_locked(&fake_lock, &fake_bus, &g_reg, 0x8u, 0x40u);
    EXPECT_EQ_STR("LRWU", g_log);      /* no 'I': still masked afterwards */
    EXPECT_FALSE(g_irq_enabled);
    EXPECT_TRUE(g_irq_pending);
    EXPECT_EQ_UINT(0x2040u, g_reg);
}

int main(void)
{
    RUN_TEST(without_a_lock_the_interrupts_update_is_lost);
    RUN_TEST(with_the_lock_the_interrupt_is_deferred_until_after_the_write);
    RUN_TEST(a_caller_that_already_masked_interrupts_stays_masked);
    return UTEST_REPORT();
}
