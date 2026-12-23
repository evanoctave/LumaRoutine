/** @file pwmplan.h
 *  @brief Turn timing requirements into STM32 timer register values. Integer arithmetic only.
 */
#ifndef PWMPLAN_H
#define PWMPLAN_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { PP_EDGE, PP_CENTER } pp_align_t;

typedef struct {
    uint32_t   timer_clk_hz;   /**< 1 .. 180000000                                   */
    uint64_t   target_mhz;     /**< PWM frequency in MILLIhertz, 1 .. 10^12          */
    unsigned   counter_bits;   /**< 16 or 32 (width of ARR; PSC is always 16 bits)   */
    pp_align_t align;
    uint64_t   min_steps;      /**< smallest acceptable number of duty steps         */
} pp_request_t;

typedef struct {
    uint16_t psc;
    uint32_t arr;              /**< at least 1                                       */
    uint64_t actual_mhz;       /**< achieved frequency in mHz, rounded half up       */
    uint64_t steps;            /**< arr + 1 (both alignments)                        */
} pp_plan_t;

/** Counter clocks in one PWM period, divided by (psc+1):
 *    edge-aligned:   arr + 1
 *    center-aligned: 2 * arr
 */

/** Timer input clock on an STM32F446.
 *  @return 0 if apb_div is not 1, 2, 4, 8 or 16. */
uint32_t pp_timer_clock_hz(uint32_t hclk_hz, unsigned apb_div, bool timpre);

/** Best PSC/ARR. With ticks = (psc+1) * period counts, minimise the exact integer residual
 *      | timer_clk_hz * 1000 - target_mhz * ticks |
 *  over all register values with steps >= min_steps; ties go to the smallest psc, then the
 *  smallest arr. (The residual is proportional to the frequency error to within the 1 % limit
 *  below, and unlike a rounded frequency it has no accidental ties.)
 *  A candidate is only acceptable if the residual is at most 1 % of timer_clk_hz * 1000.
 *  @return false for invalid arguments or if no acceptable candidate exists (*out untouched). */
bool pp_plan(const pp_request_t *req, pp_plan_t *out);

/** CCR for a duty cycle in hundredths of a percent (0..10000; larger values are clamped).
 *  PWM mode 1: edge duty = CCR/(arr+1), center duty = CCR/arr. Round half up.
 *  The result may equal arr+1 (edge, 100 %); the caller keeps arr small enough for that. */
uint32_t pp_duty_to_ccr(uint32_t arr, uint32_t duty_centipct, pp_align_t align);

/** CCR giving a pulse of pulse_ns in an edge-aligned timer, rounded half up.
 *  timer_clk_hz <= 180000000, pulse_ns <= 20000000000. */
uint64_t pp_pulse_to_ccr(uint32_t timer_clk_hz, uint16_t psc, uint64_t pulse_ns);

#endif /* PWMPLAN_H */
