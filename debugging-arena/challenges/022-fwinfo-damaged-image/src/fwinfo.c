/* fwinfo - validate an FWPK firmware package and print what is in it.
 *
 * Exit status (the flashing station's wrapper script depends on it):
 *   0  package is valid
 *   2  usage or I/O problem
 *   3  package is damaged or malformed
 */
#include <inttypes.h>
#include <stdio.h>

#include "fwimage.h"
#include "mem.h"

#define MAX_FILE_SIZE (4u * 1024u * 1024u)

static uint8_t *read_file(const char *path, size_t *len)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        perror(path);
        return NULL;
    }
    uint8_t *buf = mem_alloc(MAX_FILE_SIZE);
    if (buf == NULL) {
        fclose(fp);
        return NULL;
    }
    *len = fread(buf, 1, MAX_FILE_SIZE, fp);
    if (ferror(fp) || !feof(fp)) {
        fprintf(stderr, "fwinfo: %s: read error or file larger than %u bytes\n", path, MAX_FILE_SIZE);
        mem_free(buf);
        buf = NULL;
    }
    fclose(fp);
    return buf;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: fwinfo PACKAGE\n");
        return 2;
    }

    size_t len = 0;
    uint8_t *file = read_file(argv[1], &len);
    if (file == NULL) {
        return 2;
    }

    struct fw_image *img = NULL;
    size_t bad = (size_t)-1;
    enum fw_status status = fw_image_parse(file, len, &img, &bad);
    mem_free(file);

    if (status != FW_OK) {
        if (bad != (size_t)-1) {
            fprintf(stderr, "fwinfo: %s: segment %zu: %s\n", argv[1], bad, fw_status_text(status));
        } else {
            fprintf(stderr, "fwinfo: %s: %s\n", argv[1], fw_status_text(status));
        }
        return 3;
    }

    printf("%s: firmware %" PRIu32 ".%" PRIu32 ".%" PRIu32 ", entry 0x%08" PRIx32 ", %zu segments, %zu payload bytes\n",
           argv[1], (img->fw_version >> 16) & 0xFFu, (img->fw_version >> 8) & 0xFFu,
           img->fw_version & 0xFFu, img->entry, img->segment_count, fw_image_payload_bytes(img));
    for (size_t i = 0; i < img->segment_count; i++) {
        const struct fw_segment *seg = &img->segments[i];
        printf("  [%zu] %-8s load 0x%08" PRIx32 "  %6" PRIu32 " bytes  crc 0x%08" PRIx32 "\n",
               i, seg->name, seg->load_addr, seg->length, seg->crc);
    }
    fw_image_free(img);
    return 0;
}
