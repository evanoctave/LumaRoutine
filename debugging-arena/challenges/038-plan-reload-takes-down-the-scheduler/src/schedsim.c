/* schedsim - does what schedd does on SIGHUP: load the plan on the reload worker thread.
 *
 * Usage: schedsim PLAN_DIR ROOT_PLAN
 *
 * Plans are read from files below PLAN_DIR. The reload worker is created like schedd's:
 * with a stack of RELOAD_STACK_BYTES.
 */
#include "plan.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RELOAD_STACK_BYTES (128u * 1024u)

/* ------------------------------------------------ plan source: files, cached */

struct cached_plan {
    struct cached_plan *next;
    char               *text;
};

struct file_source {
    const char         *dir;
    struct cached_plan *cache;      /* everything handed out, freed after the load */
    unsigned            files_read;
};

static const char *file_source_get(void *ctx, const char *name)
{
    struct file_source *src = ctx;
    size_t path_len = strlen(src->dir) + 1 + strlen(name) + 1;
    char  *path = malloc(path_len);
    if (path == NULL) {
        return NULL;
    }
    snprintf(path, path_len, "%s/%s", src->dir, name);
    FILE *f = fopen(path, "rb");
    free(path);
    if (f == NULL) {
        return NULL;
    }

    size_t cap = 1024, len = 0, got;
    char  *text = malloc(cap);
    while (text != NULL && (got = fread(text + len, 1, cap - len - 1, f)) > 0) {
        len += got;
        if (len + 1 == cap) {
            char *bigger = realloc(text, cap * 2);
            if (bigger == NULL) {
                free(text);
                text = NULL;
            } else {
                text = bigger;
                cap *= 2;
            }
        }
    }
    fclose(f);
    struct cached_plan *entry = (text != NULL) ? malloc(sizeof *entry) : NULL;
    if (entry == NULL) {
        free(text);
        return NULL;
    }
    text[len] = '\0';
    entry->text = text;
    entry->next = src->cache;
    src->cache = entry;
    src->files_read++;
    return text;
}

static void file_source_release(struct file_source *src)
{
    while (src->cache != NULL) {
        struct cached_plan *entry = src->cache;
        src->cache = entry->next;
        free(entry->text);
        free(entry);
    }
}

/* ------------------------------------------------------------ reload worker */

struct reload_request {
    const char   *dir;
    const char   *root;
    plan_status_t status;
};

static plan_t g_plan;               /* the active plan: static storage, see plan.h */

static void *reload_worker(void *arg)
{
    struct reload_request *req = arg;
    struct file_source src = { req->dir, NULL, 0 };

    req->status = plan_load(&g_plan, req->root, file_source_get, &src);
    if (req->status == PLAN_OK) {
        printf("schedsim: reload ok: %zu jobs from %u plans\n", g_plan.count, src.files_read);
        for (size_t i = 0; i < g_plan.count; i++) {
            const plan_job_t *j = &g_plan.jobs[i];
            printf("  %-22s every %6lu s  (%s:%lu)\n", j->name, (unsigned long)j->period_s,
                   j->source, (unsigned long)j->line);
        }
    } else {
        printf("schedsim: reload failed: %s (%s)\n", plan_status_str(req->status), g_plan.error);
    }
    file_source_release(&src);
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s PLAN_DIR ROOT_PLAN\n", argv[0]);
        return 2;
    }
    struct reload_request req = { argv[1], argv[2], PLAN_OK };
    pthread_attr_t attr;
    pthread_t      tid;

    printf("schedsim: reloading %s/%s on a worker with a %u-byte stack\n", argv[1], argv[2],
           RELOAD_STACK_BYTES);
    fflush(stdout);
    if (pthread_attr_init(&attr) != 0 ||
        pthread_attr_setstacksize(&attr, RELOAD_STACK_BYTES) != 0 ||
        pthread_create(&tid, &attr, reload_worker, &req) != 0) {
        fprintf(stderr, "schedsim: cannot start the reload worker\n");
        return 2;
    }
    pthread_attr_destroy(&attr);
    pthread_join(tid, NULL);
    return (req.status == PLAN_OK) ? 0 : 1;
}
