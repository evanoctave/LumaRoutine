/* runlimit SECONDS COMMAND [ARGS...]
 *
 * Runs COMMAND and waits for it. If it is still running after SECONDS it is killed and
 * runlimit says so and exits with status 124. Otherwise runlimit exits with the command's
 * own status. It exists so that `make run` can demonstrate a program that never returns
 * without taking your terminal hostage (and without needing coreutils `timeout`, which
 * macOS does not ship).
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s SECONDS COMMAND [ARGS...]\n", argv[0]);
        return 2;
    }
    const long limit_s = strtol(argv[1], NULL, 10);
    if (limit_s <= 0) {
        fprintf(stderr, "runlimit: SECONDS must be a positive integer\n");
        return 2;
    }

    const pid_t child = fork();
    if (child < 0) {
        perror("runlimit: fork");
        return 2;
    }
    if (child == 0) {
        execvp(argv[2], &argv[2]);
        perror("runlimit: exec");
        _exit(127);
    }

    const struct timespec step = { 0, 50 * 1000 * 1000 };   /* poll every 50 ms */
    for (long waited_ms = 0; waited_ms < limit_s * 1000; waited_ms += 50) {
        int status = 0;
        const pid_t r = waitpid(child, &status, WNOHANG);
        if (r == child) {
            if (WIFEXITED(status)) {
                return WEXITSTATUS(status);
            }
            fprintf(stderr, "[runlimit] command died from signal %d\n", WTERMSIG(status));
            return 128 + WTERMSIG(status);
        }
        if (r < 0 && errno != EINTR) {
            perror("runlimit: waitpid");
            return 2;
        }
        nanosleep(&step, NULL);
    }

    fprintf(stderr, "\n[runlimit] '%s' is still running after %ld s and was killed.\n",
            argv[2], limit_s);
    kill(child, SIGKILL);
    (void)waitpid(child, NULL, 0);
    return 124;
}
