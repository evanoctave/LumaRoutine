/*
 * Test of the library's *default* assertion handler on a hosted build: it must print
 * "<file>:<line>: assertion failed: <expr>" to stderr and then call abort().
 *
 * abort() raises SIGABRT. This program installs a SIGABRT handler that prints a marker and exits
 * normally, so "abort() was reached" becomes visible in the output; CTest (see CMakeLists.txt)
 * passes the test only if the assertion message is followed by that marker. If the assertion did
 * not fire, or the handler returned, the marker is never printed and the test fails.
 *
 * signal(), SIGABRT and _Exit() are ISO C, so this needs no POSIX. Calling fputs() from the
 * handler is permitted here because the signal is raised synchronously by abort() (C11 7.14.1.1
 * restricts library calls only for signals that do not come from abort() or raise()).
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include "eos/error.h"

static void on_abort(int signal_number)
{
    (void)signal_number;
    (void)fputs("abort() was called\n", stderr);
    _Exit(0);
}

int main(void)
{
    volatile int value = 41; /* volatile: the compiler cannot decide the assertion at build time */

    if (signal(SIGABRT, on_abort) == SIG_ERR) {
        (void)fputs("could not install the SIGABRT handler\n", stderr);
        return 2;
    }
    EOS_ASSERT(value == 42);

    (void)fputs("BUG: execution continued after a failed assertion\n", stderr);
    return 1;
}
