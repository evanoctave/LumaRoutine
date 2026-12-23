/* small_stack.h - run a test function on a thread whose stack size is exactly known, inside a
 * child process, and tell the parent how it ended.
 *
 * Why a child process: when the code under test runs off the end of its stack the kernel
 * kills the whole process with SIGSEGV (or SIGBUS). Running every case in its own child
 * turns that into an ordinary, reportable test failure instead of a dead test runner.
 *
 * Why an explicit stack: the default thread stack differs between systems (8 MiB with glibc,
 * 512 KiB for secondary threads on macOS, 128 KiB with musl). The cases must behave the same
 * everywhere, so the harness maps the stack itself:
 *
 *      low addresses                                              high addresses
 *      [ SS_GUARD_BYTES, no access ][ stack_bytes, read/write ]
 *                                   ^ stack grows down towards the guard
 *
 * Any access below the stack lands in the guard and faults, however large the step is.
 * The stack memory starts as zero pages, so after the run the lowest non-zero byte tells
 * how deep the stack got (a lower bound: bytes that were written as zero look untouched).
 *
 * The including .c file must define _DEFAULT_SOURCE and _DARWIN_C_SOURCE before its first
 * #include (for MAP_ANON, fork, alarm under -std=c11). POSIX only (Linux, macOS).
 */
#ifndef SMALL_STACK_H
#define SMALL_STACK_H

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define SS_GUARD_BYTES   (8u * 1024u * 1024u)
#define SS_EXIT_HARNESS  125          /* child could not set the experiment up */

typedef int (*ss_fn)(void *arg);      /* return 0 = all checks held, 1..100 = failed check */

enum ss_outcome { SS_RETURNED, SS_KILLED, SS_HARNESS_ERROR };

struct ss_result {
    enum ss_outcome outcome;
    int    value;        /* SS_RETURNED: what the function returned */
    int    signal;       /* SS_KILLED: the signal number */
    size_t peak_bytes;   /* SS_RETURNED: deepest stack use observed, in bytes */
};

struct ss_thread_arg {
    ss_fn fn;
    void *arg;
    int   value;
};

static void *ss_thread_main(void *p)
{
    struct ss_thread_arg *t = p;
    t->value = t->fn(t->arg);
    return NULL;
}

/* Body of the child process: never returns. */
static void ss_child(ss_fn fn, void *arg, size_t stack_bytes, unsigned timeout_s, int report_fd)
{
    size_t total = (size_t)SS_GUARD_BYTES + stack_bytes;
    unsigned char *base = mmap(NULL, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (base == MAP_FAILED || mprotect(base, SS_GUARD_BYTES, PROT_NONE) != 0) {
        _exit(SS_EXIT_HARNESS);
    }
    unsigned char *stack_lo = base + SS_GUARD_BYTES;

    struct ss_thread_arg targ = { fn, arg, 0 };
    pthread_attr_t attr;
    pthread_t tid;
    alarm(timeout_s);                 /* a hang becomes SIGALRM, i.e. a reported failure */
    if (pthread_attr_init(&attr) != 0 ||
        pthread_attr_setstack(&attr, stack_lo, stack_bytes) != 0 ||
        pthread_create(&tid, &attr, ss_thread_main, &targ) != 0) {
        _exit(SS_EXIT_HARNESS);
    }
    pthread_join(tid, NULL);

    size_t untouched = 0;
    while (untouched < stack_bytes && stack_lo[untouched] == 0) {
        untouched++;
    }
    size_t peak = stack_bytes - untouched;
    if (write(report_fd, &peak, sizeof peak) != (ssize_t)sizeof peak) {
        _exit(SS_EXIT_HARNESS);
    }
    fflush(NULL);
    _exit(targ.value & 0x7f);
}

/* Run fn(arg) on a stack of exactly stack_bytes (a multiple of 64 KiB keeps every page size
 * happy). Kills the run after timeout_s seconds. */
static struct ss_result ss_run(ss_fn fn, void *arg, size_t stack_bytes, unsigned timeout_s)
{
    struct ss_result res = { SS_HARNESS_ERROR, 0, 0, 0 };
    int fds[2];
    fflush(NULL);
    if (pipe(fds) != 0) {
        return res;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return res;
    }
    if (pid == 0) {
        close(fds[0]);
        ss_child(fn, arg, stack_bytes, timeout_s, fds[1]);
    }
    close(fds[1]);
    size_t peak = 0;
    ssize_t got = read(fds[0], &peak, sizeof peak);
    close(fds[0]);

    int status = 0;
    if (waitpid(pid, &status, 0) != pid) {
        return res;
    }
    if (WIFSIGNALED(status)) {
        res.outcome = SS_KILLED;
        res.signal = WTERMSIG(status);
    } else if (WIFEXITED(status) && WEXITSTATUS(status) != SS_EXIT_HARNESS &&
               got == (ssize_t)sizeof peak) {
        res.outcome = SS_RETURNED;
        res.value = WEXITSTATUS(status);
        res.peak_bytes = peak;
    }
    return res;
}

static const char *ss_signal_name(int sig)
{
    switch (sig) {
    case SIGSEGV: return "SIGSEGV";
    case SIGBUS:  return "SIGBUS";
    case SIGALRM: return "SIGALRM (timed out)";
    case SIGABRT: return "SIGABRT";
    case SIGILL:  return "SIGILL";
    default:      return "signal";
    }
}

#endif /* SMALL_STACK_H */
