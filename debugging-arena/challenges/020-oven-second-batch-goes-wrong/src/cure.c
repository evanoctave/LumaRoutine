#include "cure.h"

#include <stdbool.h>

#include "heater.h"
#include "oven_hw.h"
#include "swtimer.h"

#define CONTROL_PERIOD_MS 2u
#define BAND_DECIC        30            /* "at temperature" means within 3.0 C */

static bool recipe_valid(const cure_recipe_t *r)
{
    if (r->stage_count == 0 || r->stage_count > CURE_MAX_STAGES) {
        return false;
    }
    for (uint32_t i = 0; i < r->stage_count; i++) {
        if (r->stage[i].target_decic < 250 || r->stage[i].target_decic > 2500) {
            return false;
        }
    }
    return true;
}

static void note_peak(cure_report_t *report)
{
    int32_t t = oven_temp_decic();
    if (t > report->peak_decic) {
        report->peak_decic = t;
    }
}

static cure_result_t approach(int32_t target, uint32_t limit_ms, cure_report_t *report)
{
    uint32_t start = swtimer_millis();

    while (oven_temp_decic() < target - BAND_DECIC || oven_temp_decic() > target + BAND_DECIC) {
        if (!oven_door_closed()) {
            return CURE_DOOR_OPEN;
        }
        if (swtimer_millis() - start > limit_ms) {
            return CURE_TOO_SLOW;
        }
        heater_regulate(target);
        note_peak(report);
        swtimer_sleep_ms(CONTROL_PERIOD_MS);
    }
    return CURE_OK;
}

static cure_result_t hold(const cure_stage_t *stage, cure_report_t *report, uint32_t index)
{
    uint32_t start = swtimer_millis();

    while (swtimer_millis() - start < stage->hold_ms) {
        if (!oven_door_closed()) {
            return CURE_DOOR_OPEN;
        }
        heater_regulate(stage->target_decic);
        note_peak(report);
        swtimer_sleep_ms(CONTROL_PERIOD_MS);
    }
    report->held_ms[index] = swtimer_millis() - start;
    return CURE_OK;
}

cure_result_t cure_run(const cure_recipe_t *recipe, int32_t trim_decic, cure_report_t *report)
{
    cure_recipe_t active = *recipe;     /* working copy: the recipe in flash stays untouched */
    cure_result_t result = CURE_OK;

    *report = (cure_report_t){ 0 };
    if (!recipe_valid(&active)) {
        return CURE_BAD_RECIPE;
    }
    for (uint32_t i = 0; i < active.stage_count; i++) {
        active.stage[i].target_decic += trim_decic;
    }

    for (uint32_t i = 0; i < active.stage_count && result == CURE_OK; i++) {
        result = approach(active.stage[i].target_decic, active.approach_limit_ms, report);
        if (result == CURE_OK) {
            result = hold(&active.stage[i], report, i);
        }
        if (result == CURE_OK) {
            report->target_decic[i] = active.stage[i].target_decic;
            report->stages_done++;
        }
    }
    heater_off();
    return result;
}
