/* imgcheck.c - command-line front end for image_check: read a raw .bin, print what a Cortex-M
 * core would load at reset, and say whether the vector table is plausible.
 *
 *   imgcheck FILE.bin [FLASH_BASE FLASH_SIZE RAM_BASE RAM_SIZE]     (numbers in C syntax)
 *
 * Defaults describe the STM32F446RE: flash 0x08000000 + 512 KiB, RAM 0x20000000 + 128 KiB.
 * Exit status: 0 image plausible, 1 image rejected, 2 usage or I/O error.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "image_check.h"

#define MAX_IMAGE_BYTES (4u * 1024u * 1024u)    /* larger than any flash this tool is meant for */

static uint8_t g_image[MAX_IMAGE_BYTES];        /* static: no heap, and too big for the stack */

static int parse_u32(const char *text, uint32_t *out)
{
    char *end = NULL;
    errno = 0;
    unsigned long v = strtoul(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || v > 0xFFFFFFFFul) {
        return -1;
    }
    *out = (uint32_t)v;
    return 0;
}

int main(int argc, char **argv)
{
    img_layout_t layout = { 0x08000000u, 512u * 1024u, 0x20000000u, 128u * 1024u };

    if (argc != 2 && argc != 6) {
        fprintf(stderr, "usage: %s FILE.bin [FLASH_BASE FLASH_SIZE RAM_BASE RAM_SIZE]\n", argv[0]);
        return 2;
    }
    if (argc == 6 && (parse_u32(argv[2], &layout.flash_base) != 0 ||
                      parse_u32(argv[3], &layout.flash_size) != 0 ||
                      parse_u32(argv[4], &layout.ram_base) != 0 ||
                      parse_u32(argv[5], &layout.ram_size) != 0)) {
        fprintf(stderr, "%s: layout arguments must be 32-bit numbers\n", argv[0]);
        return 2;
    }

    FILE *f = fopen(argv[1], "rb");
    if (f == NULL) {
        fprintf(stderr, "%s: cannot open %s: %s\n", argv[0], argv[1], strerror(errno));
        return 2;
    }
    size_t len = fread(g_image, 1u, sizeof g_image, f);
    int too_long = (len == sizeof g_image) && (fgetc(f) != EOF);
    int read_error = ferror(f);
    fclose(f);
    if (read_error != 0 || too_long) {
        fprintf(stderr, "%s: %s: read error or file larger than %u bytes\n", argv[0], argv[1],
                (unsigned)MAX_IMAGE_BYTES);
        return 2;
    }

    img_report_t report;
    img_status_t status = img_validate(g_image, len, &layout, IMG_SYSTEM_VECTORS, &report);

    printf("image   : %s, %lu bytes\n", argv[1], (unsigned long)len);
    printf("target  : flash 0x%08lX + %lu bytes, RAM 0x%08lX + %lu bytes\n",
           (unsigned long)layout.flash_base, (unsigned long)layout.flash_size,
           (unsigned long)layout.ram_base, (unsigned long)layout.ram_size);
    if (status != IMG_TOO_SHORT) {
        printf("at reset: MSP = 0x%08lX, PC = 0x%08lX, Thumb bit %s\n",
               (unsigned long)report.reset.msp, (unsigned long)report.reset.pc,
               report.reset.thumb ? "set" : "CLEAR");
    }
    if (status == IMG_OK) {
        printf("vectors : %lu handlers in system entries 2..15, all Thumb addresses inside the image\n",
               (unsigned long)report.handlers);
    }
    if (status == IMG_VECTOR_NOT_THUMB || status == IMG_VECTOR_OUTSIDE_IMAGE) {
        printf("vector  : entry %lu = 0x%08lX\n", (unsigned long)report.bad_vector,
               (unsigned long)img_read_le32(g_image, report.bad_vector * 4u));
    }
    printf("verdict : %s\n", img_status_text(status));
    return status == IMG_OK ? 0 : 1;
}
