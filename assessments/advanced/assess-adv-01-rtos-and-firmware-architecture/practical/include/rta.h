/* Response-time analysis for fixed-priority preemptive scheduling on one core.
 * You implement rta_analyze() in src/rta.c. This header is the contract; do not edit it. */
#ifndef ASSESS_RTA_H
#define ASSESS_RTA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RTA_MAX_TASKS     32u
#define RTA_UNSCHEDULABLE UINT32_MAX

typedef struct {
    uint32_t period;    /* T: period or minimum inter-arrival time, > 0 */
    uint32_t deadline;  /* D: relative deadline, 0 < D <= T */
    uint32_t wcet;      /* C: worst-case execution time, > 0 */
    uint32_t jitter;    /* J: worst-case release jitter, may be 0 */
    uint8_t  priority;  /* larger number = more urgent; unique across tasks */
} rta_task;

/* One critical section: task `task` (index into tasks[]) holds resource `resource` for at most
 * `length` ticks of its own execution. Critical sections are never nested. 0 < length <= C. */
typedef struct {
    uint8_t  task;
    uint8_t  resource;
    uint32_t length;
} rta_cs;

typedef struct {
    uint32_t blocking;     /* B under the immediate priority ceiling protocol */
    uint32_t response;     /* worst-case response time incl. own jitter, or RTA_UNSCHEDULABLE */
    bool     schedulable;  /* response <= deadline */
} rta_result;

/* Fill out[i] for every tasks[i] and return true.
 * Return false, leaving out[] untouched, if the input breaks any rule above, if ntasks is 0 or
 * greater than RTA_MAX_TASKS, if tasks or out is NULL, or if cs is NULL while ncs > 0.
 * blocking is reported for every task, schedulable or not. */
bool rta_analyze(const rta_task *tasks, size_t ntasks,
                 const rta_cs *cs, size_t ncs,
                 rta_result *out);

#endif
