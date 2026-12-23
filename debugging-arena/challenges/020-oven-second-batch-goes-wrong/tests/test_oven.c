/* On-target tests (run under QEMU). Exit status 0 only when every check passes. */
#include <stdbool.h>
#include <stdint.h>

#include "cure.h"
#include "heater.h"
#include "oven_hw.h"
#include "swtimer.h"
#include "uart_console.h"

static int g_failures;

static void check(bool ok, const char *what)
{
    console_puts(ok ? "ok    " : "FAIL  ");
    console_puts(what);
    console_puts("\n");
    if (!ok) {
        g_failures++;
    }
}

#define PATTERN 0xC0DE5AFEu
#define PROBE_WORDS 256u

/* Run the soft start a little deeper in the stack than the caller, as a real call chain does. */
__attribute__((noinline)) static heater_result_t soft_start_nested(const heater_cfg_t *cfg)
{
    volatile uint32_t frame[24];
    frame[0] = 0;
    heater_result_t r = heater_soft_start(cfg);
    frame[23] = frame[0];
    return r;
}

/* Fill a large local array, let time pass, and see whether anybody else wrote into it. */
__attribute__((noinline)) static uint32_t stack_words_changed(uint32_t ms)
{
    volatile uint32_t area[PROBE_WORDS];
    uint32_t changed = 0;

    for (uint32_t i = 0; i < PROBE_WORDS; i++) {
        area[i] = PATTERN;
    }
    swtimer_sleep_ms(ms);
    for (uint32_t i = 0; i < PROBE_WORDS; i++) {
        if (area[i] != PATTERN) {
            changed++;
        }
    }
    return changed;
}

/* After soft start has returned, nothing of it may touch the element or memory any more. */
static void check_quiet_after_return(void)
{
    check(stack_words_changed(200) == 0, "  locals of later functions are left alone");
    oven_pwm_set(123);
    swtimer_sleep_ms(200);
    check(oven_pwm_get() == 123, "  the element is no longer driven by the soft start");
}

static const heater_cfg_t k_cfg = {
    .ramp_duty = 500, .ramp_step = 20, .ramp_timeout_ms = 2000, .band_decic = 900,
};

static void test_cold_start(void)
{
    console_puts("cold start\n");
    oven_sim_reset(250);
    check(soft_start_nested(&k_cfg) == HEATER_OK, "  ramp completes");
    check(oven_pwm_get() == 500, "  element at the ramp duty");
    check_quiet_after_return();
}

static void test_door_opened_during_ramp(void)
{
    console_puts("door opened during the ramp\n");
    oven_sim_reset(250);
    oven_sim_open_door_in(55);
    check(soft_start_nested(&k_cfg) == HEATER_DOOR_OPEN, "  reports the door");
    check(oven_pwm_get() == 0, "  element off");
    check_quiet_after_return();
}

static void test_ramp_timeout(void)
{
    heater_cfg_t slow = k_cfg;
    slow.ramp_step = 1;
    slow.ramp_timeout_ms = 60;
    console_puts("ramp too slow\n");
    oven_sim_reset(250);
    check(soft_start_nested(&slow) == HEATER_TIMEOUT, "  times out");
    check(oven_pwm_get() == 0, "  element off");
    check_quiet_after_return();
}

static void test_warm_chamber(int32_t start_decic)
{
    console_puts("warm chamber\n");
    oven_sim_reset(start_decic);
    check(soft_start_nested(&k_cfg) == HEATER_ALREADY_WARM, "  skips the rest of the ramp");
    check_quiet_after_return();
}

static void test_cycle_after_warm_start(void)
{
    static const cure_recipe_t recipe = {
        .stage_count = 4,
        .approach_limit_ms = 4000,
        .stage = { { 1000, 200 }, { 1100, 300 }, { 1300, 250 }, { 1600, 400 } },
    };
    cure_report_t report;
    bool targets = true, holds = true;

    console_puts("cure cycle after a warm start\n");
    oven_sim_reset(950);
    check(heater_soft_start(&k_cfg) == HEATER_ALREADY_WARM, "  skips the ramp");
    check(cure_run(&recipe, 20, &report) == CURE_OK, "  cycle completes");
    check(report.stages_done == 4, "  all stages done");
    for (uint32_t i = 0; i < recipe.stage_count; i++) {
        targets = targets && report.target_decic[i] == recipe.stage[i].target_decic + 20;
        holds = holds && report.held_ms[i] >= recipe.stage[i].hold_ms &&
                report.held_ms[i] < recipe.stage[i].hold_ms + 10u;
    }
    check(targets, "  set points match the recipe plus trim");
    check(holds, "  hold times match the recipe");
}

int main(void)
{
    console_init();
    swtimer_init();

    test_cold_start();
    test_door_opened_during_ramp();
    test_ramp_timeout();
    test_warm_chamber(905);
    test_warm_chamber(1400);
    test_cycle_after_warm_start();

    console_puts(g_failures == 0 ? "all checks passed\n" : "SOME CHECKS FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
