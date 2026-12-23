/* gwsim - replays a file of subscription rules through the gateway's rule path.
 *
 * The real gateway handles SUBSCRIBE requests on a pool of worker threads that are created
 * with small stacks (SUB_WORKER_STACK_BYTES) so that a few hundred of them fit in the
 * gateway's memory budget. gwsim does the same with one worker: every line of the input
 * file is one rule; each rule is compiled and evaluated against three canned samples.
 *
 * Usage: gwsim RULES_FILE
 */
#include "filter.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SUB_WORKER_STACK_BYTES (64u * 1024u)

static const sample_t k_samples[3] = {
    { .temp = 215, .hum = 480, .batt = 3710, .rssi = -61, .seq = 1001 },
    { .temp = 342, .hum = 150, .batt = 3305, .rssi = -88, .seq = 1002 },
    { .temp = -40, .hum = 905, .batt = 2950, .rssi = -97, .seq = 1003 },
};

struct job {
    FILE *in;
    int   rules_seen;
    int   rules_accepted;
};

/* Read one line of any length. Returns a malloc'd string without the newline, NULL at EOF. */
static char *read_line(FILE *in)
{
    size_t cap = 256, len = 0;
    char  *buf = malloc(cap);
    int    c;
    if (buf == NULL) {
        return NULL;
    }
    while ((c = fgetc(in)) != EOF && c != '\n') {
        if (len + 1 >= cap) {
            char *bigger = realloc(buf, cap * 2);
            if (bigger == NULL) {
                free(buf);
                return NULL;
            }
            buf = bigger;
            cap *= 2;
        }
        buf[len++] = (char)c;
    }
    if (c == EOF && len == 0) {
        free(buf);
        return NULL;
    }
    buf[len] = '\0';
    return buf;
}

static void *worker_main(void *arg)
{
    struct job *job = arg;
    char *line;
    while ((line = read_line(job->in)) != NULL) {
        filter_t f;
        size_t   err_pos = 0;
        size_t   len = strlen(line);
        job->rules_seen++;
        printf("rule %d (%zu bytes): ", job->rules_seen, len);
        fflush(stdout);

        filter_status_t st = filter_compile(&f, line, &err_pos);
        if (st != FILTER_OK) {
            printf("refused: %s at offset %zu\n", filter_status_str(st), err_pos);
        } else {
            int hits = 0;
            for (size_t i = 0; i < sizeof k_samples / sizeof k_samples[0]; i++) {
                hits += filter_match(&f, &k_samples[i]) ? 1 : 0;
            }
            job->rules_accepted++;
            printf("accepted, matches %d of 3 samples\n", hits);
        }
        free(line);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s RULES_FILE\n", argv[0]);
        return 2;
    }
    struct job job = { .in = fopen(argv[1], "r"), .rules_seen = 0, .rules_accepted = 0 };
    if (job.in == NULL) {
        perror(argv[1]);
        return 2;
    }

    pthread_attr_t attr;
    pthread_t      tid;
    if (pthread_attr_init(&attr) != 0 ||
        pthread_attr_setstacksize(&attr, SUB_WORKER_STACK_BYTES) != 0 ||
        pthread_create(&tid, &attr, worker_main, &job) != 0) {
        fprintf(stderr, "gwsim: cannot start the subscription worker\n");
        fclose(job.in);
        return 2;
    }
    pthread_attr_destroy(&attr);
    pthread_join(tid, NULL);
    fclose(job.in);

    printf("gwsim: %d rules, %d accepted, %d refused\n", job.rules_seen, job.rules_accepted,
           job.rules_seen - job.rules_accepted);
    return 0;
}
