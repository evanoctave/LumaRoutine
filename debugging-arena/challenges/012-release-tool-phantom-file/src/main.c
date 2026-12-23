/* relman - list the images of a release manifest with their resolved paths.
 *
 *     relman <manifest> <output-dir>
 *
 * The release job feeds the third column to the checksum and signing steps.
 */
#include <stdio.h>
#include <string.h>

#include "arena.h"
#include "manifest.h"

#define MAX_MANIFEST_BYTES 8192
#define STRING_BYTES       4096

/* uint64_t-aligned storage for the string arena */
static union {
    unsigned long long align;
    unsigned char      bytes[STRING_BYTES];
} g_string_store;

static int read_file(const char *path, char *buf, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return -1;
    }
    size_t n = fread(buf, 1, cap - 1u, f);
    int    too_big = (n == cap - 1u) && (fgetc(f) != EOF);
    int    failed = ferror(f);
    fclose(f);
    if (failed || too_big) {
        return -1;
    }
    buf[n] = '\0';
    return 0;
}

int main(int argc, char **argv)
{
    static char text[MAX_MANIFEST_BYTES];
    manifest_t  manifest;
    arena_t     strings;
    int         err_line = 0;

    if (argc != 3) {
        fprintf(stderr, "usage: relman <manifest> <output-dir>\n");
        return 2;
    }
    if (read_file(argv[1], text, sizeof text) != 0) {
        fprintf(stderr, "relman: cannot read %s (missing, unreadable or larger than %d bytes)\n",
                argv[1], MAX_MANIFEST_BYTES - 1);
        return 1;
    }

    arena_init(&strings, g_string_store.bytes, sizeof g_string_store.bytes);
    int rc = manifest_parse(&manifest, &strings, text, argv[2], &err_line);
    if (rc != MAN_OK) {
        fprintf(stderr, "relman: %s:%d: %s\n", argv[1], err_line, manifest_strerror(rc));
        return 1;
    }

    for (size_t i = 0; i < manifest.count; i++) {
        const manifest_entry_t *e = &manifest.entry[i];
        if (e->has_addr) {
            printf("%-12s 0x%08lX  %s\n", e->name, (unsigned long)e->load_addr, e->path);
        } else {
            printf("%-12s %-10s  %s\n", e->name, "-", e->path);
        }
    }
    return 0;
}
