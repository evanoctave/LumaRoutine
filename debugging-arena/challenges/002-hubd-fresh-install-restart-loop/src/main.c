/* hubd - sensor hub daemon (start-up part only).
 *
 * usage: hubd --check CONFIG
 *
 * Loads and validates the configuration exactly as the daemon does at start-up and on
 * SIGHUP, prints the effective settings and exits. The network side of hubd is not part of
 * this source tree.
 */
#include <stdio.h>
#include <string.h>

#include "config.h"

int main(int argc, char **argv)
{
    config_t cfg;
    char     err[CONFIG_ERR_LEN];

    if (argc != 3 || strcmp(argv[1], "--check") != 0) {
        fprintf(stderr, "usage: %s --check CONFIG\n", argv[0]);
        return 2;
    }

    printf("hubd: loading %s\n", argv[2]);
    fflush(stdout);
    if (config_load_file(&cfg, argv[2], err, sizeof err) != 0) {
        fprintf(stderr, "hubd: configuration error: %s\n", err);
        return 1;
    }
    config_print(&cfg, stdout);
    printf("hubd: configuration OK\n");
    config_free(&cfg);
    return 0;
}
