/* Acceptance tests for lab task C (src/app.c). DO NOT EDIT: make the code pass, not the tests. */
#include "app.h"
#include "mock_mmio.h"
#include "utest.h"

enum { MODER = 0x00, OTYPER = 0x04, PUPDR = 0x0C, ODR = 0x14 };

/* Board wiring (UM1724): B1 pulls PC13 to ground when pressed; an external resistor pulls it up. */
static void b1(int pressed) { mock_drive('C', 13u, pressed ? 0 : 1); }

/* Advance time one millisecond at a time; count how often the LD2 pad changes level. */
static int run(uint32_t *now, uint32_t duration_ms)
{
    int changes = 0;
    int last = mock_pad('A', 5u);
    for (uint32_t i = 0u; i < duration_ms; i++) {
        app_poll((*now)++);
        const int level = mock_pad('A', 5u);
        if (level != last) { changes++; last = level; }
    }
    return changes;
}

/* Rattle the contact for `ms` milliseconds (alternating), ending in `final_pressed`. */
static int bounce(uint32_t *now, uint32_t ms, int final_pressed)
{
    int changes = 0;
    for (uint32_t i = 0u; i < ms; i++) {
        b1((int)(i % 2u) == 0 ? final_pressed : !final_pressed);
        changes += run(now, 1u);
    }
    b1(final_pressed);
    return changes;
}

TEST(c1_init_configures_ld2_and_b1)
{
    mock_reset();
    b1(0);
    app_init();
    EXPECT_EQ_UINT(0x00000005u, mock_ahb1enr());             /* GPIOA and GPIOC, nothing else */
    EXPECT_EQ_UINT(0xA8000400u, mock_reg('A', MODER));       /* PA5 output, debug pins intact */
    EXPECT_EQ_UINT(0u, mock_reg('A', OTYPER) & (1u << 5));   /* push-pull */
    EXPECT_EQ_UINT(0u, (mock_reg('C', MODER) >> 26) & 3u);   /* PC13 input */
    EXPECT_EQ_UINT(0u, (mock_reg('C', PUPDR) >> 26) & 3u);   /* no internal pull: the board has one */
    EXPECT_EQ_INT(0, mock_pad('A', 5u));                     /* LD2 off */
    EXPECT_EQ_UINT(0u, mock_ever_driven_high('A') & (1u << 5));
    EXPECT_EQ_UINT(0u, mock_bad_address_count());
    EXPECT_EQ_UINT(0u, mock_unclocked_access_count());
    EXPECT_EQ_UINT(0u, mock_odr_write_count());
}

TEST(c2_one_toggle_per_press_despite_bounce)
{
    uint32_t now = 0xFFFFFF00u;                              /* start close to the wrap-around */
    mock_reset();
    b1(0);
    app_init();
    EXPECT_EQ_INT(0, run(&now, 100u));

    int changes = 0;
    for (int press = 1; press <= 3; press++) {
        changes += bounce(&now, 8u, 1);                      /* contact closes, rattling for 8 ms */
        changes += run(&now, 150u);                          /* held */
        EXPECT_EQ_INT(press, changes);                       /* toggled once, during the hold */
        EXPECT_EQ_INT(press % 2, mock_pad('A', 5u));
        changes += bounce(&now, 8u, 0);                      /* contact opens, rattling */
        changes += run(&now, 150u);
        EXPECT_EQ_INT(press, changes);                       /* a release toggles nothing */
    }
    EXPECT_EQ_UINT(0u, mock_odr_write_count());
    EXPECT_EQ_UINT(0u, mock_bad_address_count());
}

TEST(c3_short_disturbances_are_ignored)
{
    uint32_t now = 0u;
    int changes = 0;
    mock_reset();
    b1(0);
    app_init();
    changes += run(&now, 50u);
    b1(1);
    changes += run(&now, 19u);                               /* 19 ms active: one short of 20 */
    b1(0);
    changes += run(&now, 100u);
    EXPECT_EQ_INT(0, changes);
    EXPECT_EQ_INT(0, mock_pad('A', 5u));
}

TEST(c4_init_twice_restarts_cleanly)
{
    uint32_t now = 0u;
    mock_reset();
    b1(0);
    app_init();
    b1(1);
    (void)run(&now, 100u);
    EXPECT_EQ_INT(1, mock_pad('A', 5u));
    b1(0);
    app_init();                                              /* e.g. after a soft restart */
    EXPECT_EQ_INT(0, mock_pad('A', 5u));
    EXPECT_EQ_INT(0, run(&now, 100u));
}

int main(void)
{
    RUN_TEST(c1_init_configures_ld2_and_b1);
    RUN_TEST(c2_one_toggle_per_press_despite_bounce);
    RUN_TEST(c3_short_disturbances_are_ignored);
    RUN_TEST(c4_init_twice_restarts_cleanly);
    return UTEST_REPORT();
}
