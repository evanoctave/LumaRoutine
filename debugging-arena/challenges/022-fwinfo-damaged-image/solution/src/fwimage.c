/* FWPK package reader, see fwimage.h. */
#include "fwimage.h"

#include <string.h>

#include "crc32.h"
#include "mem.h"

#define FW_FORMAT_VERSION 1u

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

const char *fw_status_text(enum fw_status status)
{
    switch (status) {
    case FW_OK:              return "ok";
    case FW_ERR_TRUNCATED:   return "file is truncated";
    case FW_ERR_MAGIC:       return "not an FWPK package";
    case FW_ERR_VERSION:     return "unsupported package format version";
    case FW_ERR_HEADER_CRC:  return "header CRC mismatch";
    case FW_ERR_LAYOUT:      return "invalid segment layout";
    case FW_ERR_SEGMENT_CRC: return "payload CRC mismatch";
    case FW_ERR_OVERLAP:     return "load addresses overlap";
    case FW_ERR_NOMEM:       return "out of memory";
    }
    return "unknown error";
}

/* Everything that can be checked without allocating: sizes, magic, version, header CRC. */
static enum fw_status check_header(const uint8_t *buf, size_t len, size_t *count)
{
    if (buf == NULL || len < FW_HEADER_SIZE) {
        return FW_ERR_TRUNCATED;
    }
    if (memcmp(buf, "FWPK", 4) != 0) {
        return FW_ERR_MAGIC;
    }
    if (rd16(buf + 4) != FW_FORMAT_VERSION) {
        return FW_ERR_VERSION;
    }

    size_t n = rd16(buf + 6);
    if (n == 0 || n > FW_MAX_SEGMENTS) {
        return FW_ERR_LAYOUT;
    }
    size_t table_len = n * FW_ENTRY_SIZE;
    if (len < FW_HEADER_SIZE + table_len || rd32(buf + 16) > len) {
        return FW_ERR_TRUNCATED;
    }

    uint32_t crc = crc32_update(0, buf, 20);
    crc = crc32_update(crc, buf + FW_HEADER_SIZE, table_len);
    if (crc != rd32(buf + 20)) {
        return FW_ERR_HEADER_CRC;
    }
    *count = n;
    return FW_OK;
}

/* Fill one segment from its table entry and copy its payload out of the file buffer. */
static enum fw_status load_segment(struct fw_segment *seg, const uint8_t *entry,
                                   const uint8_t *buf, size_t total_len)
{
    memcpy(seg->name, entry, 8);
    seg->name[8] = '\0';
    seg->load_addr = rd32(entry + 8);
    uint32_t offset = rd32(entry + 12);
    seg->length = rd32(entry + 16);
    seg->crc = rd32(entry + 20);

    if (seg->length == 0 || offset < FW_HEADER_SIZE || offset > total_len ||
        seg->length > total_len - offset) {
        return FW_ERR_LAYOUT;
    }
    if (seg->load_addr + seg->length < seg->load_addr) {
        return FW_ERR_LAYOUT;                    /* wraps around the 32-bit address space */
    }

    seg->data = mem_alloc(seg->length);
    if (seg->data == NULL) {
        return FW_ERR_NOMEM;
    }
    memcpy(seg->data, buf + offset, seg->length);

    if (crc32_update(0, seg->data, seg->length) != seg->crc) {
        /* The payload copy stays attached to the segment: the image owns it from the moment
         * seg->data is set, and fw_image_free() is the one place that releases it. */
        return FW_ERR_SEGMENT_CRC;
    }
    return FW_OK;
}

/* The bootloader programs segments in table order and cannot cope with two of them writing
 * the same flash words. Returns the index of the first offending segment, or count. */
static size_t find_overlap(const struct fw_image *img)
{
    for (size_t i = 1; i < img->segment_count; i++) {
        const struct fw_segment *a = &img->segments[i];
        for (size_t j = 0; j < i; j++) {
            const struct fw_segment *b = &img->segments[j];
            if (a->load_addr < b->load_addr + b->length && b->load_addr < a->load_addr + a->length) {
                return i;
            }
        }
    }
    return img->segment_count;
}

enum fw_status fw_image_parse(const uint8_t *buf, size_t len, struct fw_image **out,
                              size_t *bad_segment)
{
    size_t count = 0;
    enum fw_status status;

    *out = NULL;
    status = check_header(buf, len, &count);
    if (status != FW_OK) {
        return status;
    }

    struct fw_image *img = mem_calloc(1, sizeof *img);
    if (img == NULL) {
        return FW_ERR_NOMEM;
    }
    img->fw_version = rd32(buf + 8);
    img->entry = rd32(buf + 12);
    img->segments = mem_calloc(count, sizeof *img->segments);
    if (img->segments == NULL) {
        status = FW_ERR_NOMEM;
        goto fail;
    }
    img->segment_count = count;

    size_t total_len = rd32(buf + 16);
    for (size_t i = 0; i < count; i++) {
        const uint8_t *entry = buf + FW_HEADER_SIZE + i * FW_ENTRY_SIZE;
        status = load_segment(&img->segments[i], entry, buf, total_len);
        if (status != FW_OK) {
            if (bad_segment != NULL && status != FW_ERR_NOMEM) {
                *bad_segment = i;
            }
            goto fail;
        }
    }

    size_t clash = find_overlap(img);
    if (clash != count) {
        if (bad_segment != NULL) {
            *bad_segment = clash;
        }
        status = FW_ERR_OVERLAP;
        goto fail;
    }

    *out = img;
    return FW_OK;

fail:
    fw_image_free(img);
    return status;
}

void fw_image_free(struct fw_image *img)
{
    if (img == NULL) {
        return;
    }
    for (size_t i = 0; i < img->segment_count; i++) {
        mem_free(img->segments[i].data);
    }
    mem_free(img->segments);
    mem_free(img);
}

const struct fw_segment *fw_image_find(const struct fw_image *img, uint32_t addr)
{
    for (size_t i = 0; i < img->segment_count; i++) {
        const struct fw_segment *seg = &img->segments[i];
        if (addr >= seg->load_addr && addr - seg->load_addr < seg->length) {
            return seg;
        }
    }
    return NULL;
}

size_t fw_image_payload_bytes(const struct fw_image *img)
{
    size_t total = 0;
    for (size_t i = 0; i < img->segment_count; i++) {
        total += img->segments[i].length;
    }
    return total;
}
