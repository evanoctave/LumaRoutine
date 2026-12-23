/*
 * ex11_altstack.c - solution to exercise 11: report a stack overflow instead of dying
 * silently. POSIX (Linux, macOS); not ISO C. Verified on Linux x86-64 only.
 *
 * Why an alternate stack is mandatory: the kernel runs a signal handler on the
 * interrupted thread's stack by default. When the signal IS "the stack is exhausted",
 * there is nowhere to push the handler's frame, and the process is killed as if no
 * handler had been installed. sigaltstack() registers a separate block of memory, and
 * SA_ONSTACK tells the kernel to switch to it for this handler.
 *
 * Why the handler must not return: returning restarts the faulting instruction, which
 * faults again. The only safe exits are _exit() or a longjmp to a point whose stack is
 * intact. Inside the handler only async-signal-safe functions may be used: write() and
 * _exit() are, printf() and exit() are not.
 *
 * Do not run this under AddressSanitizer: ASan installs its own SIGSEGV handling.
 */
#define _XOPEN_SOURCE 700

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ALT_STACK_BYTES (64u * 1024u)
#define EXIT_STACK_OVERFLOW 3

static volatile sig_atomic_t g_depth; /* written by the recursion, read by the handler */

/* Async-signal-safe decimal output: no stdio, no heap, a few bytes of the alt stack. */
static void write_unsigned(unsigned long value)
{
    char digits[24];
    size_t n = sizeof digits;

    do {
        digits[--n] = (char)('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u);
    (void)!write(STDERR_FILENO, &digits[n], sizeof digits - n);
}

static void on_fault(int signo, siginfo_t *info, void *context)
{
    static const char msg1[] = "stack overflow: fault while ";
    static const char msg2[] = " calls deep; exiting with status 3\n";

    (void)signo;
    (void)info;
    (void)context;
    (void)!write(STDERR_FILENO, msg1, sizeof msg1 - 1u);
    write_unsigned((unsigned long)g_depth);
    (void)!write(STDERR_FILENO, msg2, sizeof msg2 - 1u);
    _exit(EXIT_STACK_OVERFLOW);
}

static int install_overflow_reporter(void)
{
    static unsigned char alt_stack[ALT_STACK_BYTES]; /* static: must outlive this function */
    stack_t ss;
    struct sigaction sa;

    memset(&ss, 0, sizeof ss);
    ss.ss_sp = alt_stack;
    ss.ss_size = sizeof alt_stack;
    ss.ss_flags = 0;
    if (sigaltstack(&ss, NULL) != 0) {
        return -1;
    }
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    /* Linux reports a guard-page hit as SIGSEGV, macOS as SIGBUS or SIGSEGV: catch both. */
    if (sigaction(SIGSEGV, &sa, NULL) != 0 || sigaction(SIGBUS, &sa, NULL) != 0) {
        return -1;
    }
    return 0;
}

static unsigned long dive(unsigned long depth)
{
    volatile unsigned char ballast[512];

    ballast[0] = (unsigned char)depth;
    g_depth = (sig_atomic_t)depth;
    return dive(depth + 1u) + ballast[0];
}

int main(int argc, char **argv)
{
    if (install_overflow_reporter() != 0) {
        perror("install_overflow_reporter");
        return 1;
    }
    if (argc > 1 && strcmp(argv[1], "--no-overflow") == 0) {
        puts("handler installed; not recursing");
        return 0;
    }
    printf("unreachable: %lu\n", dive(1));
    return 0;
}
