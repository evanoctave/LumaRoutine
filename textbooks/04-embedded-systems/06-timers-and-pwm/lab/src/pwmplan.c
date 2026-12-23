#include "pwmplan.h"

/* TODO(lab): implement. The stubs only make the tests link. */

uint32_t pp_timer_clock_hz(uint32_t hclk_hz, unsigned apb_div, bool timpre)
{
    (void)hclk_hz; (void)apb_div; (void)timpre;
    return 0u;
}

bool pp_plan(const pp_request_t *req, pp_plan_t *out)
{
    (void)req; (void)out;
    return false;
}

uint32_t pp_duty_to_ccr(uint32_t arr, uint32_t duty_centipct, pp_align_t align)
{
    (void)arr; (void)duty_centipct; (void)align;
    return 0u;
}

uint64_t pp_pulse_to_ccr(uint32_t timer_clk_hz, uint16_t psc, uint64_t pulse_ns)
{
    (void)timer_clk_hz; (void)psc; (void)pulse_ns;
    return 0u;
}
