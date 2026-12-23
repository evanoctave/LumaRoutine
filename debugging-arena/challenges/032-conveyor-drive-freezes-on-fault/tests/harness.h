/* Minimal test support for this challenge: CHECK(), a watchdog that turns a hang into a
 * failure, and a "gate" (a one-shot event built from a mutex and a condition variable)
 * for forcing a particular interleaving between threads.
 *
 * Plain C11 + POSIX threads so that it builds unchanged on Linux and macOS.
 */
#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int         h_failures;
static char        h_current[96] = "(start-up)";

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            h_failures++;                                                        \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);             \
        }                                                                        \
    } while (0)

static inline void h_begin(const char *name)
{
    snprintf(h_current, sizeof h_current, "%s", name);
    printf("[ RUN  ] %s\n", name);
}

static inline void h_end(void)
{
    printf("[ DONE ] %s\n", h_current);
}

/* SIGALRM handler: only async-signal-safe calls (write, _exit). */
static void h_on_alarm(int sig)
{
    static const char a[] = "\nFAIL: watchdog expired while running: ";
    static const char b[] = "\n      The test did not finish in time - some thread is blocked forever.\n";
    (void)sig;
    (void)!write(STDOUT_FILENO, a, sizeof a - 1);
    (void)!write(STDOUT_FILENO, h_current, strlen(h_current));
    (void)!write(STDOUT_FILENO, b, sizeof b - 1);
    _exit(3);
}

/* Arm (or re-arm) the watchdog: the whole process exits with status 3 after `seconds`. */
static inline void h_watchdog(unsigned seconds)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = h_on_alarm;
    sigemptyset(&sa.sa_mask);
    (void)sigaction(SIGALRM, &sa, NULL);
    (void)alarm(seconds);
}

static inline int h_finish(void)
{
    (void)alarm(0);
    if (h_failures != 0) {
        printf("\nFAILED: %d check(s) failed\n", h_failures);
        return 1;
    }
    printf("\nPASS: all checks passed\n");
    return 0;
}

static inline void h_sleep_ms(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) { }
}

/* ---- gate: closed until somebody opens it; stays open ------------------------------- */
typedef struct {
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    int             open;
} gate_t;

#define GATE_INITIALIZER { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0 }

static inline void gate_open(gate_t *g)
{
    pthread_mutex_lock(&g->mu);
    g->open = 1;
    pthread_cond_broadcast(&g->cv);
    pthread_mutex_unlock(&g->mu);
}

/* Wait until the gate is open. timeout_ms < 0 waits forever.
 * Returns 1 if the gate is open, 0 if the timeout expired first. */
static inline int gate_wait(gate_t *g, long timeout_ms)
{
    struct timespec deadline;
    int             is_open;

    clock_gettime(CLOCK_REALTIME, &deadline);
    if (timeout_ms > 0) {
        deadline.tv_sec  += timeout_ms / 1000;
        deadline.tv_nsec += (timeout_ms % 1000) * 1000000L;
        if (deadline.tv_nsec >= 1000000000L) {
            deadline.tv_sec  += 1;
            deadline.tv_nsec -= 1000000000L;
        }
    }
    pthread_mutex_lock(&g->mu);
    while (!g->open) {
        if (timeout_ms < 0) {
            pthread_cond_wait(&g->cv, &g->mu);
        } else if (pthread_cond_timedwait(&g->cv, &g->mu, &deadline) == ETIMEDOUT) {
            break;
        }
    }
    is_open = g->open;
    pthread_mutex_unlock(&g->mu);
    return is_open;
}

#endif /* TEST_HARNESS_H */
