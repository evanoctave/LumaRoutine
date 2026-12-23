/* Waiting for a flag that a signal handler sets (the host stand-in for an ISR).
 *
 * Built WITHOUT -DFIXED this program is DELIBERATELY BROKEN: writing a plain
 * static object from a signal handler is undefined behaviour (C11 7.14.1.1p5),
 * and at -O2 the loop in main never re-reads the flag. A second alarm acts as
 * a watchdog so the demonstration terminates.
 */
#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef FIXED
static volatile sig_atomic_t tick;
#else
static int tick;
#endif

static volatile sig_atomic_t alarms;

static void on_alarm(int sig)
{
    (void)sig;
    alarms++;
    if (alarms == 1) {
        tick = 1;
        alarm(1); /* arm the watchdog */
    } else {
        static const char msg[] = "watchdog: main never saw tick\n";
        ssize_t n = write(STDOUT_FILENO, msg, sizeof msg - 1);
        (void)n;
        _Exit(2);
    }
}

int main(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_alarm;
    if (sigaction(SIGALRM, &sa, NULL) != 0) {
        perror("sigaction");
        return 1;
    }
    puts("waiting for tick...");
    fflush(stdout);
    alarm(1);

    while (!tick) {
        /* nothing: the loop body gives the compiler no reason to re-read */
    }

    alarm(0);
    puts("saw tick");
    return 0;
}
