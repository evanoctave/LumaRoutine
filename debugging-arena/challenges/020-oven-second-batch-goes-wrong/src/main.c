/* Bench run: the first two batches of a shift, back to back. */
#include <stdint.h>

#include "cure.h"
#include "heater.h"
#include "preheat.h"
#include "swtimer.h"
#include "uart_console.h"

static const heater_cfg_t k_heater = {
    .ramp_duty = 600, .ramp_step = 15, .ramp_timeout_ms = 2000, .band_decic = 800,
};

static const cure_recipe_t k_recipe = {
    .stage_count = 3,
    .approach_limit_ms = 4000,
    .stage = {
        { .target_decic = 900,  .hold_ms = 400 },       /* dry out  */
        { .target_decic = 1200, .hold_ms = 600 },       /* gel      */
        { .target_decic = 1500, .hold_ms = 800 },       /* cure     */
    },
};

static swtimer_t         s_uptime_timer;
static volatile uint32_t s_uptime_ticks;

static void count_uptime(void *ctx)
{
    volatile uint32_t *ticks = ctx;
    (*ticks)++;
}

static void put_temp(int32_t decic)
{
    console_put_u32((uint32_t)decic / 10u);
    console_putc('.');
    console_put_u32((uint32_t)decic % 10u);
}

static void print_report(cure_result_t result, const cure_report_t *r)
{
    static const char *const names[] = { "complete", "DOOR OPEN", "TOO SLOW", "BAD RECIPE" };

    console_puts("  result: ");
    console_puts(names[result]);
    console_puts("\n");
    for (uint32_t i = 0; i < r->stages_done; i++) {
        console_puts("  stage ");
        console_put_u32(i + 1u);
        console_puts(": set point ");
        put_temp(r->target_decic[i]);
        console_puts(" C (recipe ");
        put_temp(k_recipe.stage[i].target_decic);
        console_puts("), held ");
        console_put_u32(r->held_ms[i]);
        console_puts(" ms (recipe ");
        console_put_u32(k_recipe.stage[i].hold_ms);
        console_puts(")\n");
    }
    console_puts("  peak chamber temperature ");
    put_temp(r->peak_decic);
    console_puts(" C\n");
}

static void run_batch(uint32_t number)
{
    cure_report_t report;

    console_puts("batch ");
    console_put_u32(number);
    console_puts("\n");

    heater_result_t ramp = preheat(&k_heater);
    if (ramp == HEATER_OK || ramp == HEATER_ALREADY_WARM) {
        print_report(cure_run(&k_recipe, 0, &report), &report);
    }
}

int main(void)
{
    console_init();
    swtimer_init();
    swtimer_start(&s_uptime_timer, 1000, count_uptime, (void *)&s_uptime_ticks);

    run_batch(1);
    swtimer_sleep_ms(300);              /* unload, load: the chamber is still hot */
    run_batch(2);
    return 0;
}
