/** @file timebase.h
 *  @brief Pick PSC and ARR for an up-counting, edge-aligned STM32 timer.
 */
#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t psc;          /**< value for TIMx->PSC (divides by psc+1)          */
    uint32_t arr;          /**< value for TIMx->ARR (period is arr+1 counts)    */
    double   actual_hz;    /**< update frequency these values really produce    */
    double   error_ppm;    /**< (actual - target) / target * 1e6                */
} timebase_t;

/** Smallest prescaler (hence finest duty resolution) whose rounded ARR fits.
 *
 *  This is deliberately NOT a minimum-error search: a larger PSC can sometimes hit the target
 *  exactly where the smallest one cannot.
 *
 *  @param timer_clk_hz  clock at the prescaler input
 *  @param target_hz     wanted update (or PWM) frequency, > 0
 *  @param arr_max       0xFFFF for a 16-bit timer, 0xFFFFFFFF for TIM2/TIM5
 *  @return false if the frequency is unreachable
 */
bool timebase_first_fit(uint32_t timer_clk_hz, uint32_t target_hz, uint32_t arr_max,
                        timebase_t *out);

#endif /* TIMEBASE_H */
