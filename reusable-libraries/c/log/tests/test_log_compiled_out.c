/**
 * @file test_log_compiled_out.c
 * @brief Built with the compile-time level at WARN and without source locations, to check what a
 *        removed log call does (nothing) and what a surviving one records. Linked into test_log.
 */
#define EOS_LOG_COMPILE_LEVEL EOS_LOG_LEVEL_WARN
#define EOS_LOG_WITH_LOCATION 0
#include "eos/log.h"

int compiled_out_run(eos_log_t *log);

/* Returns how many times a log argument was evaluated. */
int compiled_out_run(eos_log_t *log)
{
    int evaluations = 0;
    int only_used_for_logging = 7; /* must not raise an "unused variable" warning */

    EOS_LOG_TRACE_TO(log, "out", "t %d", ++evaluations);
    EOS_LOG_DEBUG_TO(log, "out", "d %d %d", ++evaluations, only_used_for_logging);
    EOS_LOG_INFO_TO(log, "out", "i %d", ++evaluations);
    EOS_LOG_INFO("out", "plain string to the default logger");
    EOS_LOG_WARN_TO(log, "out", "w %d", ++evaluations);
    EOS_LOG_ERROR_TO(log, "out", "e");
    return evaluations;
}
