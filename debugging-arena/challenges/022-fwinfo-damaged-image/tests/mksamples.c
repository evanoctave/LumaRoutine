/* Writes the sample packages `make run` feeds to fwinfo:
 *   good.img       a valid three-segment package
 *   truncated.img  the same file cut off in the middle of the last payload
 *   bitflip.img    the same file with one payload bit inverted (what an interrupted or
 *                  noisy transfer leaves behind)
 * Part of the test kit - do not edit. */
#include <stdio.h>

#include "mkimage.h"

static int write_file(const char *dir, const char *name, const uint8_t *data, size_t len)
{
    char path[512];
    (void)snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        perror(path);
        return -1;
    }
    size_t written = fwrite(data, 1, len, fp);
    return (fclose(fp) == 0 && written == len) ? 0 : -1;
}

int main(int argc, char **argv)
{
    static const struct mk_segment segs[] = {
        { ".vectors", 0x08004000u, 392, 0x11 },
        { ".text",    0x08004188u, 9200, 0x42 },
        { ".data",    0x08006578u, 640, 0x99 },
    };
    static uint8_t buf[16384];

    if (argc != 2) {
        fprintf(stderr, "usage: mksamples OUTPUT_DIR\n");
        return 2;
    }
    size_t len = mk_image(buf, sizeof buf, segs, 3);
    if (len == 0 || write_file(argv[1], "good.img", buf, len) != 0) {
        return 1;
    }
    if (write_file(argv[1], "truncated.img", buf, len - 300) != 0) {
        return 1;
    }
    buf[FW_HEADER_SIZE + 3 * FW_ENTRY_SIZE + 392 + 5000] ^= 0x04;     /* inside .text */
    if (write_file(argv[1], "bitflip.img", buf, len) != 0) {
        return 1;
    }
    return 0;
}
