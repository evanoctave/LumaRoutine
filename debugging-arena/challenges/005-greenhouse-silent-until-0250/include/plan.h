/**
 * @file plan.h
 * @brief The control plan: which sensor drives which output, and when to raise an alarm.
 *
 * One rule per line, options in ANY order:
 *
 *     rule sensor=NAME output=NAME on=T off=T [alarm=OUTPUT] [alarm_below=T] [max_on=N]
 *
 * T is in tenths of a degree (0..600). The output switches on at or below `on` and off at or
 * above `off`. With `alarm`, that output is switched on while the temperature is below
 * `alarm_below`. `max_on` limits how many consecutive ticks the rule keeps its output on (0: no
 * limit). Any output, the siren included, may be named by several rules; it is on while at
 * least one of them asks for it. '#' starts a comment.
 */
#ifndef PLAN_H
#define PLAN_H

#include <stddef.h>

#include "registry.h"

#define PLAN_MAX_RULES 8u

typedef struct {
    int       on_below;
    int       off_above;
    int       alarm_below;
    int       max_on;
    sensor_t *sensor;
    output_t *output;
    output_t *alarm;      /**< NULL: this rule raises no alarm */
    int       on_for;     /**< run time: consecutive ticks this rule has asked for heat/on */
    int       alarming;   /**< run time: this rule's alarm condition is active */
} rule_t;

typedef struct {
    rule_t rules[PLAN_MAX_RULES];
    size_t count;
} plan_t;

/** Parse one line into @p plan. Blank lines and comments are accepted. @return 0 or -1. */
int plan_add_line(plan_t *plan, registry_t *reg, const char *line);

/** @return 0, or -1 after printing the offending line number to stderr. */
int plan_load(plan_t *plan, registry_t *reg, const char *path);

#endif /* PLAN_H */
