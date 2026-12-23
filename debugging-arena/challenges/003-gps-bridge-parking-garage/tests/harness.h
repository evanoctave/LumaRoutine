/* tests/harness.h - tiny test harness for this challenge (plain C11 + POSIX, no dependencies).
 *
 * Every test case runs in its own child process. A case that crashes (SIGSEGV, SIGBUS,
 * SIGABRT, ...) or hangs is reported as a failed case and the remaining cases still run,
 * so a single `make test` shows the whole picture.
 *
 * Include this header FIRST in the test file: it requests the POSIX declarations
 * (fork, waitpid, alarm) that -std=c11 hides by default.
 *
 * You do not need to edit this file to solve the challenge.
 */
#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef H_CASE_TIMEOUT_S
#define H_CASE_TIMEOUT_S 10u          /* a case that runs longer than this is killed */
#endif

static int h_checks_failed;           /* per case; lives in the child process */
static int h_cases_run;
static int h_cases_failed;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            h_checks_failed++;                                                        \
            printf("    check failed (%s:%d): %s\n", __FILE__, __LINE__, #cond);      \
        }                                                                             \
    } while (0)

#define CHECK_MSG(cond, msg)                                                          \
    do {                                                                              \
        if (!(cond)) {                                                                \
            h_checks_failed++;                                                        \
            printf("    check failed (%s:%d): %s\n      -> %s\n", __FILE__, __LINE__, \
                   #cond, (msg));                                                     \
        }                                                                             \
    } while (0)

#define CHECK_INT(expected, actual)                                                   \
    do {                                                                              \
        long long h_e_ = (long long)(expected);                                       \
        long long h_a_ = (long long)(actual);                                         \
        if (h_e_ != h_a_) {                                                           \
            h_checks_failed++;                                                        \
            printf("    check failed (%s:%d): %s\n      expected %lld, got %lld\n",   \
                   __FILE__, __LINE__, #actual, h_e_, h_a_);                          \
        }                                                                             \
    } while (0)

#define CHECK_STR(expected, actual)                                                   \
    do {                                                                              \
        const char *h_e_ = (expected);                                                \
        const char *h_a_ = (actual);                                                  \
        if (h_a_ == NULL || strcmp(h_e_, h_a_) != 0) {                                \
            h_checks_failed++;                                                        \
            printf("    check failed (%s:%d): %s\n      expected \"%s\"\n"            \
                   "      got      %s%s%s\n", __FILE__, __LINE__, #actual, h_e_,      \
                   h_a_ ? "\"" : "", h_a_ ? h_a_ : "NULL", h_a_ ? "\"" : "");         \
        }                                                                             \
    } while (0)

#define CHECK_NEAR(expected, actual, tol)                                             \
    do {                                                                              \
        double h_e_ = (double)(expected);                                             \
        double h_a_ = (double)(actual);                                               \
        double h_d_ = h_e_ > h_a_ ? h_e_ - h_a_ : h_a_ - h_e_;                        \
        if (!(h_d_ <= (double)(tol))) {                                               \
            h_checks_failed++;                                                        \
            printf("    check failed (%s:%d): %s\n      expected %.6f, got %.6f\n",   \
                   __FILE__, __LINE__, #actual, h_e_, h_a_);                          \
        }                                                                             \
    } while (0)

static inline const char *h_signal_name(int sig)
{
    switch (sig) {
    case SIGSEGV: return "SIGSEGV (invalid memory access)";
    case SIGBUS:  return "SIGBUS (invalid memory access)";
    case SIGABRT: return "SIGABRT (abort() - often the C library or a sanitizer reporting a problem)";
    case SIGFPE:  return "SIGFPE (arithmetic error)";
    case SIGILL:  return "SIGILL (illegal instruction)";
    case SIGALRM: return "SIGALRM (case timed out)";
    default:      return "a signal";
    }
}

/* Run one case in a child process; returns 0 when it passed. */
static inline int h_run_case(const char *name, void (*fn)(void))
{
    int   status = 0;
    pid_t pid;

    printf("[ RUN  ] %s\n", name);
    fflush(stdout);
    fflush(stderr);
    h_cases_run++;

    pid = fork();
    if (pid < 0) {
        perror("fork");
        exit(2);
    }
    if (pid == 0) {
        (void)alarm(H_CASE_TIMEOUT_S);
        h_checks_failed = 0;
        fn();
        fflush(stdout);
        fflush(stderr);
        _exit(h_checks_failed == 0 ? 0 : 1);
    }
    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        exit(2);
    }
    if (WIFSIGNALED(status)) {
        printf("[ CRASH] %s - killed by signal %d: %s\n", name, WTERMSIG(status),
               h_signal_name(WTERMSIG(status)));
        h_cases_failed++;
        return 1;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        printf("[ FAIL ] %s\n", name);
        h_cases_failed++;
        return 1;
    }
    printf("[  OK  ] %s\n", name);
    return 0;
}

#define RUN_CASE(fn) (void)h_run_case(#fn, fn)

/* Print the summary; use as `return h_report();` from main. */
static inline int h_report(void)
{
    printf("\n%d case(s) run, %d failed\n", h_cases_run, h_cases_failed);
    if (h_cases_failed == 0) {
        printf("ALL TESTS PASSED\n");
    } else {
        printf("TESTS FAILED\n");
    }
    return h_cases_failed == 0 ? 0 : 1;
}

#endif /* TEST_HARNESS_H */
