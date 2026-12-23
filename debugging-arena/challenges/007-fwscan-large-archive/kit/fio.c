/**
 * @file fio.c
 * @brief File access layer (see fio.h). READ-ONLY part of the challenge kit.
 */
#include "fio.h"

#include <stdlib.h>
#include <string.h>

struct fio_entry {
    struct fio_entry *next;
    FILE *file;
    unsigned long serial;
    char mode[8];
    char path[];
};

static struct fio_entry *g_open; /* newest first */
static size_t g_open_count;
static unsigned long g_total_opens;

FILE *fio_open(const char *path, const char *mode)
{
    size_t path_len = strlen(path);
    struct fio_entry *entry = malloc(sizeof *entry + path_len + 1);
    if (entry == NULL) {
        return NULL;
    }
    FILE *file = fopen(path, mode);
    if (file == NULL) {
        free(entry); /* free() does not disturb errno on the platforms we build for */
        return NULL;
    }
    entry->file = file;
    entry->serial = ++g_total_opens;
    strncpy(entry->mode, mode, sizeof entry->mode - 1);
    entry->mode[sizeof entry->mode - 1] = '\0';
    memcpy(entry->path, path, path_len + 1);
    entry->next = g_open;
    g_open = entry;
    g_open_count++;
    return file;
}

int fio_close(FILE *file)
{
    if (file == NULL) {
        return EOF;
    }
    for (struct fio_entry **link = &g_open; *link != NULL; link = &(*link)->next) {
        struct fio_entry *entry = *link;
        if (entry->file == file) {
            *link = entry->next;
            g_open_count--;
            free(entry);
            return fclose(file);
        }
    }
    fprintf(stderr, "fio: closing a handle that is not open through fio (%p)\n", (void *)file);
    abort();
}

size_t fio_open_count(void)
{
    return g_open_count;
}

unsigned long fio_total_opens(void)
{
    return g_total_opens;
}

static void dump_oldest_first(const struct fio_entry *entry, FILE *out)
{
    if (entry == NULL) {
        return;
    }
    dump_oldest_first(entry->next, out);
    fprintf(out, "  #%-6lu %-3s %s\n", entry->serial, entry->mode, entry->path);
}

void fio_dump_open(FILE *out)
{
    fprintf(out, "fio: %lu file(s) open\n", (unsigned long)g_open_count);
    dump_oldest_first(g_open, out);
}
