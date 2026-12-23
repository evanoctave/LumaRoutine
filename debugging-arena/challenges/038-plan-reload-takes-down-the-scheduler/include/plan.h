/**
 * @file plan.h
 * @brief Loader for schedule plans (format: docs/plan-format.md).
 *
 * A plan is a text file of job definitions. A plan may include other plans; the scheduler
 * loads the root plan and everything it includes into one flat job table.
 *
 *     # nightly maintenance
 *     job rotate-logs every 6h run /usr/libexec/rotate --all
 *     include lines/line-3.plan
 *
 * The loader does not touch the filesystem itself: it asks a caller-supplied function for
 * the text of a plan by name, which keeps it testable and lets the daemon cache files.
 */
#ifndef SCHED_PLAN_H
#define SCHED_PLAN_H

#include <stddef.h>
#include <stdint.h>

#define PLAN_MAX_INCLUDE_DEPTH 16     /**< levels of include below the root plan */
#define PLAN_MAX_JOBS          128
#define PLAN_NAME_MAX          256    /**< plan name incl. NUL, after resolving the include */
#define PLAN_LINE_MAX          1024   /**< longest line incl. NUL */
#define PLAN_PATH_MAX          4096   /**< work space for building a plan name */
#define PLAN_JOB_NAME_MAX      32
#define PLAN_COMMAND_MAX       160
#define PLAN_ERROR_MAX         200

typedef enum {
    PLAN_OK = 0,
    PLAN_ERR_NOT_FOUND,   /**< the source has no plan of that name */
    PLAN_ERR_SYNTAX,      /**< a line does not follow the format */
    PLAN_ERR_NAME,        /**< include name empty, too long or leaving the plan root */
    PLAN_ERR_DEPTH,       /**< includes nested deeper than PLAN_MAX_INCLUDE_DEPTH */
    PLAN_ERR_CYCLE,       /**< a plan includes itself, directly or indirectly */
    PLAN_ERR_DUPLICATE,   /**< two jobs with the same name */
    PLAN_ERR_TOO_MANY     /**< more than PLAN_MAX_JOBS jobs */
} plan_status_t;

typedef struct {
    char     name[PLAN_JOB_NAME_MAX];
    uint32_t period_s;                  /**< run every period_s seconds */
    char     command[PLAN_COMMAND_MAX];
    char     source[PLAN_NAME_MAX];     /**< plan that defines the job */
    uint32_t line;                      /**< line number in that plan, from 1 */
} plan_job_t;

/** A loaded plan. About 60 KiB: keep it in static or heap storage, not on a stack. */
typedef struct {
    plan_job_t jobs[PLAN_MAX_JOBS];
    size_t     count;
    char       error[PLAN_ERROR_MAX];   /**< "name:line: what went wrong" after a failure */
} plan_t;

/**
 * Supplies the text of a plan.
 * @return NUL-terminated text that stays valid until plan_load() returns, or NULL when
 *         there is no plan called @p name
 */
typedef const char *(*plan_source_fn)(void *ctx, const char *name);

/**
 * Load @p root_name and everything it includes.
 *
 * Jobs appear in @p plan in the order a reader meets them, an include being replaced by the
 * jobs of the included plan. Include names are relative to the directory part of the
 * including plan's name ("a/b.plan" including "c/d.plan" loads "a/c/d.plan"); "." and ".."
 * segments are resolved; a leading "/" means relative to the plan root.
 *
 * Reentrant: uses no static state, so different threads may load different plans.
 *
 * @return PLAN_OK, or the first error (then plan->count is 0 and plan->error says where)
 */
plan_status_t plan_load(plan_t *plan, const char *root_name, plan_source_fn source, void *ctx);

/** Human-readable name of a status code (never NULL). */
const char *plan_status_str(plan_status_t st);

#endif /* SCHED_PLAN_H */
