/**
 * @file mkarchive.c
 * @brief Fills a directory with firmware images the way the release archive looks: one image
 *        per release, a few of them damaged. READ-ONLY part of the challenge.
 *
 * usage: mkarchive <existing directory> <number of images>
 */
#include <stdio.h>
#include <stdlib.h>

#include "fwi_make.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <existing directory> <number of images>\n", argv[0]);
        return 2;
    }
    unsigned count = (unsigned)strtoul(argv[2], NULL, 10);

    for (unsigned n = 1; n <= count; n++) {
        char path[512];
        enum fwi_defect defect = FWI_INTACT;
        if (n % 97 == 41) {
            defect = FWI_PAYLOAD_BIT_FLIP; /* bit rot on the old NAS */
        } else if (n % 131 == 77) {
            defect = FWI_CUT_IN_PAYLOAD; /* an interrupted upload */
        }
        snprintf(path, sizeof path, "%s/rel-%04u.fwi", argv[1], n);
        if (fwi_write_file(path, (uint16_t)(0x4100u + n % 3), (uint8_t)(1 + n / 100),
                           (uint8_t)(n % 100), n, 2000 + (n * 37u) % 6000u, defect) != 0) {
            perror(path);
            return 1;
        }
    }
    printf("mkarchive: %u images written to %s\n", count, argv[1]);
    return 0;
}
