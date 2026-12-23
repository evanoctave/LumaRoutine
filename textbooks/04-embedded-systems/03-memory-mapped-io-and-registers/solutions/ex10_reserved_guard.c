/* ex10_reserved_guard.c -- solution to exercise 10: a fake register block that polices the
 * rules a reference manual states in words:
 *   - reserved bits must be written with their reset value (0 here),
 *   - a write-only register must not be read,
 *   - a register containing rc_w1 flags must not be read-modify-written.
 * The guard is a host-side MODEL of an invented timer "TMR"; it only counts violations.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "utest.h"

typedef struct {
    volatile uint32_t CR;  /* 0x00: bit 0 EN (rw), bit 1 ONESHOT (rw), bits 7:4 DIV (rw)      */
    volatile uint32_t SR;  /* 0x04: bit 0 OVF (rc_w1), bit 1 CMPF (rc_w1)                     */
    volatile uint32_t CMD; /* 0x08: write-only, bit 0 RESTART, bit 1 LATCH; reads as 0        */
    volatile uint32_t CNT; /* 0x0C: read-only counter                                         */
} tmr_regs_t;

#define TMR_CR_EN       (1u << 0)
#define TMR_CR_DIV_Pos  4u
#define TMR_CR_DIV_Msk  (0xFu << TMR_CR_DIV_Pos)
#define TMR_SR_OVF      (1u << 0)
#define TMR_SR_CMPF     (1u << 1)
#define TMR_CMD_RESTART (1u << 0)

/* ---- the guard --------------------------------------------------------------------------- */
enum { REG_CR, REG_SR, REG_CMD, REG_CNT, REG_COUNT };

struct reg_rule {
    uint32_t defined;    /* bits that exist; everything else is reserved        */
    uint32_t rc_w1;      /* rc_w1 flags                                         */
    bool write_only;
    bool read_only;
};

static const struct reg_rule g_rules[REG_COUNT] = {
    [REG_CR]  = { .defined = 0x000000F3u },
    [REG_SR]  = { .defined = 0x00000003u, .rc_w1 = 0x00000003u },
    [REG_CMD] = { .defined = 0x00000003u, .write_only = true },
    [REG_CNT] = { .defined = 0xFFFFFFFFu, .read_only = true },
};

static tmr_regs_t g_tmr;
static unsigned g_reserved_writes, g_write_only_reads, g_read_only_writes, g_rmw_on_w1c;
static int g_last_read = -1; /* index of the register read by the previous access, or -1 */

static int index_of(const volatile uint32_t *reg)
{
    return (int)(reg - &g_tmr.CR); /* the four registers are consecutive uint32_t */
}

static uint32_t rd(const volatile uint32_t *reg)
{
    int i = index_of(reg);
    g_last_read = i;
    if (g_rules[i].write_only) {
        g_write_only_reads++;
        return 0u;
    }
    return *reg;
}

static void wr(volatile uint32_t *reg, uint32_t value)
{
    int i = index_of(reg);
    const struct reg_rule *r = &g_rules[i];

    if ((value & ~r->defined) != 0u) {
        g_reserved_writes++;
    }
    if (r->read_only) {
        g_read_only_writes++;
    }
    if (r->rc_w1 != 0u && g_last_read == i) {
        g_rmw_on_w1c++; /* a write that directly follows a read of the same flag register */
    }
    g_last_read = -1;

    if (r->read_only) {
        return;
    }
    if (r->write_only) {
        return; /* a command register stores nothing */
    }
    {
        uint32_t rw = r->defined & ~r->rc_w1;
        uint32_t next = (*reg & ~rw) | (value & rw); /* rw bits take the written value */
        next &= ~(value & r->rc_w1);                 /* rc_w1: a written 1 clears      */
        *reg = next;
    }
}

static unsigned violations(void)
{
    return g_reserved_writes + g_write_only_reads + g_read_only_writes + g_rmw_on_w1c;
}

static void setup(void)
{
    memset(&g_tmr, 0, sizeof g_tmr);
    g_reserved_writes = g_write_only_reads = g_read_only_writes = g_rmw_on_w1c = 0u;
    g_last_read = -1;
}

/* ---- the driver from the exercise, as given (three defects) ------------------------------ */
static void tmr_start_buggy(tmr_regs_t *t, uint32_t div)
{
    wr(&t->CR, 0xFFFFFF00u | (div << TMR_CR_DIV_Pos) | TMR_CR_EN); /* 1s into reserved bits */
    wr(&t->CMD, rd(&t->CMD) | TMR_CMD_RESTART);                    /* reads a write-only reg */
    wr(&t->SR, rd(&t->SR) | TMR_SR_OVF);                           /* RMW on rc_w1 flags     */
}

/* ---- the corrected driver ---------------------------------------------------------------- */
static bool tmr_start_fixed(tmr_regs_t *t, uint32_t div)
{
    if (div > (TMR_CR_DIV_Msk >> TMR_CR_DIV_Pos)) {
        return false;
    }
    wr(&t->SR, TMR_SR_OVF);                                     /* one write, only OVF      */
    wr(&t->CR, (rd(&t->CR) & ~TMR_CR_DIV_Msk) | (div << TMR_CR_DIV_Pos) | TMR_CR_EN);
    wr(&t->CMD, TMR_CMD_RESTART);                               /* commands are just written */
    return true;
}

TEST(the_guard_catches_all_three_defects_of_the_given_driver)
{
    setup();
    g_tmr.SR = TMR_SR_OVF | TMR_SR_CMPF; /* two flags pending */

    tmr_start_buggy(&g_tmr, 3u);

    EXPECT_EQ_UINT(1u, g_reserved_writes);
    EXPECT_EQ_UINT(1u, g_write_only_reads);
    EXPECT_EQ_UINT(1u, g_rmw_on_w1c);
    EXPECT_EQ_UINT(0u, g_tmr.SR);        /* and CMPF was destroyed as a side effect */
}

TEST(the_fixed_driver_produces_no_violation_and_keeps_the_other_flag)
{
    setup();
    g_tmr.SR = TMR_SR_OVF | TMR_SR_CMPF;

    EXPECT_TRUE(tmr_start_fixed(&g_tmr, 3u));

    EXPECT_EQ_UINT(0u, violations());
    EXPECT_EQ_UINT(TMR_SR_CMPF, g_tmr.SR);
    EXPECT_EQ_UINT((3u << TMR_CR_DIV_Pos) | TMR_CR_EN, g_tmr.CR);
}

TEST(the_fixed_driver_rejects_a_divider_that_does_not_fit)
{
    setup();
    EXPECT_FALSE(tmr_start_fixed(&g_tmr, 16u));
    EXPECT_EQ_UINT(0u, g_tmr.CR);
}

int main(void)
{
    RUN_TEST(the_guard_catches_all_three_defects_of_the_given_driver);
    RUN_TEST(the_fixed_driver_produces_no_violation_and_keeps_the_other_flag);
    RUN_TEST(the_fixed_driver_rejects_a_divider_that_does_not_fit);
    return UTEST_REPORT();
}
