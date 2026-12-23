/**
 * @file heater.h
 * @brief Element control: inrush-limiting soft start and closed-loop regulation.
 */
#ifndef HEATER_H
#define HEATER_H

#include <stdint.h>

typedef struct {
    uint32_t ramp_duty;         /**< duty at the end of the ramp, permille */
    uint32_t ramp_step;         /**< duty added every 10 ms, permille */
    uint32_t ramp_timeout_ms;   /**< give up if the ramp takes longer than this */
    int32_t  band_decic;        /**< at or above this temperature no (further) ramp is needed */
} heater_cfg_t;

typedef enum {
    HEATER_OK = 0,              /**< ramp complete, element at ramp_duty */
    HEATER_ALREADY_WARM,        /**< chamber is warm enough; the caller may regulate at once */
    HEATER_DOOR_OPEN,           /**< aborted, element off */
    HEATER_TIMEOUT              /**< aborted, element off */
} heater_result_t;

/**
 * @brief Bring the element up gently. Blocks until the ramp has ended one way or another.
 *
 * Once this function has returned, the soft start no longer drives the element.
 */
heater_result_t heater_soft_start(const heater_cfg_t *cfg);

/** One step of the proportional controller towards `target_decic`. */
void heater_regulate(int32_t target_decic);

void heater_off(void);

#endif /* HEATER_H */
