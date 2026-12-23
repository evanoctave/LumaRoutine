/**
 * @file cure.h
 * @brief Runs a multi-stage cure recipe: heat to each stage temperature and hold it.
 */
#ifndef CURE_H
#define CURE_H

#include <stdint.h>

#define CURE_MAX_STAGES 4

typedef struct {
    int32_t  target_decic;
    uint32_t hold_ms;
} cure_stage_t;

typedef struct {
    uint32_t     stage_count;
    uint32_t     approach_limit_ms;     /**< longest allowed time to reach a stage temperature */
    cure_stage_t stage[CURE_MAX_STAGES];
} cure_recipe_t;

/** What was really done, for the batch record. */
typedef struct {
    uint32_t stages_done;
    int32_t  target_decic[CURE_MAX_STAGES];     /**< set point used, trim included */
    uint32_t held_ms[CURE_MAX_STAGES];
    int32_t  peak_decic;
} cure_report_t;

typedef enum { CURE_OK = 0, CURE_DOOR_OPEN, CURE_TOO_SLOW, CURE_BAD_RECIPE } cure_result_t;

/**
 * @brief Run `recipe`, adding the operator's `trim_decic` to every stage temperature.
 *
 * Blocks until the cycle ends. The element is off when it returns.
 */
cure_result_t cure_run(const cure_recipe_t *recipe, int32_t trim_decic, cure_report_t *report);

#endif /* CURE_H */
