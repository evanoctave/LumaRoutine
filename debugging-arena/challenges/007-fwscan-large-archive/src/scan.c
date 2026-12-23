/**
 * @file scan.c
 * @brief Walks a release-archive directory and checks every image in it.
 */
#include "fwscan.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "memtrack.h"

struct name_list {
    char **names;
    size_t count;
    size_t capacity;
};

static void names_free(struct name_list *list)
{
    for (size_t i = 0; i < list->count; i++) {
        mt_free(list->names[i]);
    }
    mt_free(list->names);
    list->names = NULL;
    list->count = 0;
    list->capacity = 0;
}

static int names_add(struct name_list *list, const char *name)
{
    if (list->count == list->capacity) {
        size_t capacity = list->capacity != 0 ? list->capacity * 2 : 64;
        char **grown = mt_realloc(list->names, capacity * sizeof *grown);
        if (grown == NULL) {
            return -1;
        }
        list->names = grown;
        list->capacity = capacity;
    }
    char *copy = mt_strdup(name);
    if (copy == NULL) {
        return -1;
    }
    list->names[list->count++] = copy;
    return 0;
}

static int has_suffix(const char *name, const char *suffix)
{
    size_t name_len = strlen(name);
    size_t suffix_len = strlen(suffix);
    return name_len > suffix_len && strcmp(name + name_len - suffix_len, suffix) == 0;
}

static int by_name(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* Collect the names of all image files in `dir`, sorted. readdir() order is arbitrary and the
 * nightly report must be comparable from one night to the next. */
static int collect_names(const char *dir, struct name_list *list)
{
    DIR *handle = opendir(dir);
    if (handle == NULL) {
        return -1;
    }
    int result = 0;
    struct dirent *entry;
    while ((entry = readdir(handle)) != NULL) {
        if (!has_suffix(entry->d_name, FWI_SUFFIX)) {
            continue;
        }
        if (names_add(list, entry->d_name) != 0) {
            errno = ENOMEM;
            result = -1;
            break;
        }
    }
    int saved = errno;
    closedir(handle);
    errno = saved;
    if (result == 0 && list->count > 1) {
        qsort(list->names, list->count, sizeof *list->names, by_name);
    }
    return result;
}

int scan_directory(const char *dir, scan_report_fn report, void *ctx, scan_summary_t *summary)
{
    struct name_list list = {0};
    memset(summary, 0, sizeof *summary);

    if (collect_names(dir, &list) != 0) {
        int saved = errno;
        names_free(&list);
        errno = saved;
        return -1;
    }

    size_t dir_len = strlen(dir);
    int result = 0;
    for (size_t i = 0; i < list.count; i++) {
        size_t path_size = dir_len + 1 + strlen(list.names[i]) + 1;
        char *path = mt_malloc(path_size);
        if (path == NULL) {
            errno = ENOMEM;
            result = -1;
            break;
        }
        snprintf(path, path_size, "%s/%s", dir, list.names[i]);

        img_info_t info;
        img_verdict_t verdict = image_check(path, &info);
        mt_free(path);

        summary->total++;
        summary->by_verdict[verdict]++;
        if (report != NULL) {
            report(list.names[i], verdict, &info, ctx);
        }
    }

    int saved = errno;
    names_free(&list);
    errno = saved;
    return result;
}
