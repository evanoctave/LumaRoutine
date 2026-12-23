/**
 * @file error_assert.c
 * @brief Default assertion handler.
 *
 * It lives in its own translation unit and is a weak symbol, for two reasons that both lead to
 * the same result - an application that defines its own eos_error_assert_failed() gets its own:
 *
 *  - with a static library, the linker only extracts an archive member to satisfy an undefined
 *    symbol; if the application already defines the handler, this file is never pulled in;
 *  - if this object is linked explicitly anyway (objects listed on the link line, or a compiler
 *    without archive semantics), `weak` makes the application's strong definition win instead
 *    of producing a "multiple definition" error.
 */
#include "eos/error.h"

/* A cross toolchain with a C library (newlib, picolibc) is "hosted" as far as the compiler is
 * concerned unless -ffreestanding is given; set EOS_ERROR_HOSTED=0 there to avoid stdio. */
#ifndef EOS_ERROR_HOSTED
#define EOS_ERROR_HOSTED __STDC_HOSTED__
#endif

#if EOS_ERROR_HOSTED
#include <stdio.h>
#include <stdlib.h>
#endif

EOS_WEAK EOS_ERROR_NORETURN void eos_error_assert_failed(const char *file, uint32_t line,
                                                         const char *expr)
{
#if EOS_ERROR_HOSTED
    (void)fprintf(stderr, "%s:%lu: assertion failed: %s\n", (file != NULL) ? file : "?",
                  (unsigned long)line, (expr != NULL) ? expr : "");
    (void)fflush(stderr); /* abort() is not required to flush open streams */
    abort();
#else
    /* No output device, no reset mechanism and no interrupt controller are known here, so the
     * only safe generic action is to stop making progress. The arguments are deliberately left
     * alone: nothing after this point overwrites them, so a debugger halted in this loop can
     * still inspect them, and an armed watchdog will eventually reset the system. */
    EOS_UNUSED(file);
    EOS_UNUSED(line);
    EOS_UNUSED(expr);
    for (;;) {
    }
#endif
}
