/** @file timer_model.h
 *  @brief A HOST MODEL of one STM32 timer channel: counter, ARR/CCR preload, PWM modes.
 *
 *  It models what RM0390 describes for up-counting and center-aligned counting, one counter
 *  clock per step (the prescaler is left out). It is a teaching model, not a hardware reference.
 */
#ifndef TIMER_MODEL_H
#define TIMER_MODEL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    /* what software wrote (preload registers) */
    uint16_t arr, ccr;
    /* what the comparators use (shadow registers) */
    uint16_t arr_active, ccr_active;
    bool arpe;          /**< TIMx_CR1.ARPE  : ARR buffered until the update event  */
    bool ocpe;          /**< TIMx_CCMRx.OCxPE: CCR buffered until the update event */
    bool center;        /**< center-aligned counting                               */
    bool mode2;         /**< false = PWM mode 1, true = PWM mode 2                 */
    uint16_t cnt;
    bool down;
} timer_model_t;

/** Load both shadows and start from 0, like writing EGR.UG before setting CEN. */
void tm_init(timer_model_t *t, uint16_t arr, uint16_t ccr);
void tm_write_arr(timer_model_t *t, uint16_t arr);
void tm_write_ccr(timer_model_t *t, uint16_t ccr);
/** Output level during the current count. */
bool tm_output(const timer_model_t *t);
/** Advance one counter clock. Returns true if an update event occurred. */
bool tm_step(timer_model_t *t);

#endif /* TIMER_MODEL_H */
