/* gwstats - replay a capture of field samples through the gateway core and print statistics.
 *
 *   gwstats SITE.conf CAPTURE.txt
 *
 * Capture format: one sample per line, "<source-id> <value in 1/1000 unit>", `#` comments.
 */
#include <stdio.h>
#include <stdlib.h>

#include "gateway.h"

static int replay(gateway_t *gw, FILE *fp)
{
    char line[96];
    unsigned long accepted = 0;

    while (fgets(line, sizeof line, fp) != NULL) {
        int source = 0;
        long value = 0;
        if (line[0] == '#' || sscanf(line, "%i %ld", &source, &value) != 2 ||
            source < 0 || source > 0xFFFF) {
            continue;
        }
        if (gw_ingest(gw, (uint16_t)source, (int32_t)value) == GW_OK) {
            accepted++;
        }
    }
    printf("replayed capture: %lu sample(s) accepted\n", accepted);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s SITE.conf CAPTURE.txt\n", argv[0]);
        return 2;
    }
    gateway_t *gw = gw_create();
    if (gw == NULL) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    FILE *conf = fopen(argv[1], "r");
    if (conf == NULL) {
        perror(argv[1]);
        gw_destroy(gw);
        return 1;
    }
    unsigned bad_line = 0;
    int rc = gw_load_config(gw, conf, &bad_line);
    fclose(conf);
    if (rc != GW_OK) {
        fprintf(stderr, "%s:%u: statement rejected (error %d)\n", argv[1], bad_line, rc);
        gw_destroy(gw);
        return 1;
    }
    printf("loaded %s\n", argv[1]);

    FILE *cap = fopen(argv[2], "r");
    if (cap == NULL) {
        perror(argv[2]);
        gw_destroy(gw);
        return 1;
    }
    (void)replay(gw, cap);
    fclose(cap);

    gw_print_stats(gw, stdout);
    gw_destroy(gw);
    return 0;
}
