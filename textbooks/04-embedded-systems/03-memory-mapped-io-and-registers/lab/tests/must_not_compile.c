/* tests/must_not_compile.c -- GIVEN, do not edit. `make test` expects this file to be
 * REJECTED by the compiler: EVC_CAPT is read-only in the manual, so assigning to it must be
 * a compile-time error once evc_regs.h is correct. */
#include "evc_regs.h"

void must_not_compile(evc_regs_t *evc);

void must_not_compile(evc_regs_t *evc)
{
    evc->CAPT = 1u;
}
