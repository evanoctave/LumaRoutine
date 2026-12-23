/* noderegd - replay a capture of management frames through the node registry.
 *
 * usage: noderegd <capture>
 * A capture is a text file, one frame per line as hex bytes; '#' starts a comment.
 */
#include <stdio.h>

#include "registry.h"

#define FRAME_MAX 800

static int hex_nibble(int c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

static size_t parse_hex(const char *line, uint8_t *out, size_t cap)
{
    size_t n = 0;
    int    high = -1;
    for (; *line != '\0' && *line != '#'; line++) {
        int v = hex_nibble((unsigned char)*line);
        if (v < 0) {
            continue;
        }
        if (high < 0) {
            high = v;
        } else if (n < cap) {
            out[n++] = (uint8_t)((high << 4) | v);
            high = -1;
        }
    }
    return n;
}

static void list_nodes(const registry_t *r)
{
    printf("registered nodes: %zu\n", registry_count(r));
    for (int i = 0; i < REG_MAX_NODES; i++) {
        const node_record_t *n = r->node[i];
        if (n != NULL) {
            printf("  %5u  %-12.20s %-6.12s %.40s\n", n->node_id, n->text,
                   n->text + n->version_at, n->text + n->location_at);
        }
    }
}

int main(int argc, char **argv)
{
    static void      *storage[REG_STORAGE_BYTES / sizeof(void *) + 1];
    static registry_t registry;
    char              line[2 * FRAME_MAX + 64];
    uint8_t           frame[FRAME_MAX];
    unsigned          number = 0;

    if (argc != 2) {
        fprintf(stderr, "usage: noderegd <capture>\n");
        return 2;
    }
    FILE *in = fopen(argv[1], "r");
    if (in == NULL) {
        perror(argv[1]);
        return 2;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (registry_init(&registry, storage, sizeof storage) != 0) {
        fprintf(stderr, "noderegd: registry_init failed\n");
        fclose(in);
        return 1;
    }

    while (fgets(line, sizeof line, in) != NULL) {
        size_t len = parse_hex(line, frame, sizeof frame);
        if (len == 0u) {
            continue;
        }
        reg_status_t s = registry_handle(&registry, frame, len);
        number++;
        printf("frame %2u (%3zu bytes): %s\n", number, len, reg_status_name(s));
    }
    fclose(in);
    list_nodes(&registry);
    printf("rejected frames: %u\n", registry.rejected);
    return 0;
}
