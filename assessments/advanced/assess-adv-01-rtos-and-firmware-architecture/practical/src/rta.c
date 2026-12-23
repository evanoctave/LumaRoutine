/* Implement the contract in include/rta.h. No dynamic allocation, no floating point. */
#include "rta.h"

bool rta_analyze(const rta_task *tasks, size_t ntasks,
                 const rta_cs *cs, size_t ncs,
                 rta_result *out)
{
    (void)tasks; (void)ntasks; (void)cs; (void)ncs; (void)out;
    return false; /* starting point: not implemented */
}
