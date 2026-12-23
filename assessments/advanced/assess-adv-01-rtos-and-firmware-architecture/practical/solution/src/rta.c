/* Reference solution: response-time analysis with ceiling-protocol blocking and release jitter. */
#include "rta.h"

static bool input_valid(const rta_task *tasks, size_t ntasks, const rta_cs *cs, size_t ncs)
{
    for (size_t i = 0; i < ntasks; i++) {
        const rta_task *t = &tasks[i];
        if (t->period == 0u || t->wcet == 0u || t->deadline == 0u || t->deadline > t->period) {
            return false;
        }
        for (size_t j = 0; j < i; j++) {
            if (tasks[j].priority == t->priority) {
                return false;
            }
        }
    }
    for (size_t k = 0; k < ncs; k++) {
        if (cs[k].task >= ntasks || cs[k].length == 0u || cs[k].length > tasks[cs[k].task].wcet) {
            return false;
        }
    }
    return true;
}

/* Highest priority among all users of a resource. */
static uint8_t ceiling_of(const rta_task *tasks, const rta_cs *cs, size_t ncs, uint8_t resource)
{
    uint8_t ceiling = 0u;
    for (size_t k = 0; k < ncs; k++) {
        if (cs[k].resource == resource && tasks[cs[k].task].priority > ceiling) {
            ceiling = tasks[cs[k].task].priority;
        }
    }
    return ceiling;
}

/* Under the ceiling protocol a job is blocked at most once: by the longest section of a
 * lower-priority task whose resource ceiling reaches this task's priority. */
static uint32_t blocking_of(const rta_task *tasks, const rta_cs *cs, size_t ncs, size_t i)
{
    uint32_t worst = 0u;
    for (size_t k = 0; k < ncs; k++) {
        if (tasks[cs[k].task].priority < tasks[i].priority
            && ceiling_of(tasks, cs, ncs, cs[k].resource) >= tasks[i].priority
            && cs[k].length > worst) {
            worst = cs[k].length;
        }
    }
    return worst;
}

static uint32_t response_of(const rta_task *tasks, size_t ntasks, size_t i, uint32_t blocking)
{
    const rta_task *self = &tasks[i];
    const uint64_t base = (uint64_t)self->wcet + blocking;
    uint64_t w = base;

    /* w only grows, and we stop as soon as it passes the deadline, so the loop terminates. */
    for (;;) {
        if (w + self->jitter > self->deadline) {
            return RTA_UNSCHEDULABLE;
        }
        uint64_t next = base;
        for (size_t j = 0; j < ntasks; j++) {
            const rta_task *hp = &tasks[j];
            if (hp->priority <= self->priority) {
                continue;
            }
            uint64_t releases = (w + hp->jitter + hp->period - 1u) / hp->period;
            /* One product fits in 64 bits; bail out before the running sum can grow past D. */
            next += releases * hp->wcet;
            if (next > self->deadline) {
                return RTA_UNSCHEDULABLE;
            }
        }
        if (next == w) {
            return (uint32_t)(w + self->jitter);
        }
        w = next;
    }
}

bool rta_analyze(const rta_task *tasks, size_t ntasks,
                 const rta_cs *cs, size_t ncs,
                 rta_result *out)
{
    if (tasks == NULL || out == NULL || (cs == NULL && ncs > 0u)
        || ntasks == 0u || ntasks > RTA_MAX_TASKS
        || !input_valid(tasks, ntasks, cs, ncs)) {
        return false;
    }
    for (size_t i = 0; i < ntasks; i++) {
        out[i].blocking = blocking_of(tasks, cs, ncs, i);
        out[i].response = response_of(tasks, ntasks, i, out[i].blocking);
        out[i].schedulable = out[i].response != RTA_UNSCHEDULABLE;
    }
    return true;
}
