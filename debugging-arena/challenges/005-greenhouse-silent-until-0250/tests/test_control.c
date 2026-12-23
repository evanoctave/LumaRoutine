/* Tests for the greenhouse controller. Do not edit - fix the code under src/ instead. */
#include "harness.h"

#include "control.h"

static registry_t reg;
static plan_t     plan;

enum { HEATER, MAT, FAN, SIREN };

static void fresh(void)
{
    registry_init(&reg);
    memset(&plan, 0, sizeof plan);
}

/* Loading a plan must leave the device table exactly as registry_init() made it. */
static void check_devices_untouched(void)
{
    static registry_t pristine;

    registry_init(&pristine);
    for (size_t i = 0; i < REG_OUTPUTS; i++) {
        CHECK(reg.outputs[i].name == pristine.outputs[i].name);
        CHECK(reg.outputs[i].drive == pristine.outputs[i].drive);
        CHECK_INT(pristine.outputs[i].pin, reg.outputs[i].pin);
        CHECK_INT(0, reg.outputs[i].on);
    }
}

static void check_rule(const rule_t *r)
{
    CHECK(r->sensor == &reg.sensors[0]);
    CHECK(r->output == &reg.outputs[HEATER]);
    CHECK(r->alarm == &reg.outputs[SIREN]);
    CHECK_INT(80, r->on_below);
    CHECK_INT(100, r->off_above);
    CHECK_INT(50, r->alarm_below);
    CHECK_INT(240, r->max_on);
}

static void options_in_any_order(void)
{
    static const char *const opt[] = {
        "sensor=bench_temp", "output=bench_heater", "on=80", "off=100",
        "alarm=siren", "alarm_below=50", "max_on=240",
    };
    const size_t n = sizeof opt / sizeof opt[0];

    /* every rotation, forwards and backwards */
    for (size_t start = 0; start < n; start++) {
        for (int dir = 0; dir < 2; dir++) {
            char line[160] = "rule";

            for (size_t k = 0; k < n; k++) {
                size_t i = dir ? (start + n - k) % n : (start + k) % n;

                strcat(line, " ");
                strcat(line, opt[i]);
            }
            fresh();
            CHECK_INT(0, plan_add_line(&plan, &reg, line));
            CHECK_INT(1, plan.count);
            check_rule(&plan.rules[0]);
            check_devices_untouched();
        }
    }
}

static void shared_siren_through_a_cold_night(void)
{
    fresh();
    CHECK_INT(0, plan_add_line(&plan, &reg,
        "rule sensor=bench_temp output=bench_heater on=80 off=100 alarm=siren alarm_below=50 max_on=240"));
    CHECK_INT(0, plan_add_line(&plan, &reg,
        "rule sensor=prop_temp output=prop_mat on=180 off=200 max_on=120 alarm_below=150 alarm=siren"));

    reg.sensors[0].value = 90;
    reg.sensors[1].value = 190;
    control_step(&plan);
    CHECK_INT(0, reg.outputs[SIREN].on);

    reg.sensors[1].value = 140;         /* propagator cold */
    control_step(&plan);
    CHECK_INT(1, reg.outputs[SIREN].on);
    CHECK_INT(1, reg.outputs[MAT].on);

    reg.sensors[1].value = 190;
    reg.sensors[0].value = 40;          /* bench cold */
    control_step(&plan);
    CHECK_INT(1, reg.outputs[SIREN].on);
    CHECK_INT(1, reg.outputs[HEATER].on);

    reg.sensors[0].value = 90;
    control_step(&plan);
    CHECK_INT(0, reg.outputs[SIREN].on);
}

static void frost_bell_shares_the_siren(void)
{
    fresh();
    CHECK_INT(0, plan_add_line(&plan, &reg,
        "rule sensor=bench_temp output=bench_heater on=80 off=100 alarm=siren alarm_below=40 max_on=240"));
    CHECK_INT(0, plan_add_line(&plan, &reg,
        "rule sensor=bench_temp output=siren on=50 off=70"));

    reg.sensors[0].value = 45;
    control_step(&plan);
    CHECK_INT(1, reg.outputs[SIREN].on);
    reg.sensors[0].value = 90;
    control_step(&plan);
    CHECK_INT(0, reg.outputs[SIREN].on);
}

static void bad_lines_are_refused(void)
{
    fresh();
    CHECK_INT(0, plan_add_line(&plan, &reg, "   # only a comment\n"));
    CHECK_INT(-1, plan_add_line(&plan, &reg, "rule sensor=nope output=fan on=1 off=2"));
    CHECK_INT(-1, plan_add_line(&plan, &reg, "rule sensor=prop_temp output=fan on=1 off=2 alarm=bell"));
    CHECK_INT(-1, plan_add_line(&plan, &reg, "rule sensor=prop_temp output=fan on=9 off=2"));
    CHECK_INT(0, plan.count);
    check_devices_untouched();
}

int main(void)
{
    RUN_CASE(options_in_any_order);
    RUN_CASE(shared_siren_through_a_cold_night);
    RUN_CASE(frost_bell_shares_the_siren);
    RUN_CASE(bad_lines_are_refused);
    return h_report();
}
