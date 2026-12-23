/**
 * @file image.c
 * @brief Checks one "FWI1" firmware image file (layout in fwscan.h).
 */
#include "fwscan.h"

#include <errno.h>
#include <string.h>

#include "crc32.h"
#include "fio.h"

#define CHUNK_SIZE 4096u

static uint16_t rd_le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t rd_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

/*
 * Size of the file in bytes. Needed before the payload is read: an image whose header
 * announces more (or less) payload than the file holds is rejected without reading megabytes
 * of it first.
 * Returns 0 and stores the size, or -1 with errno set.
 */
static int file_size(const char *path, uint32_t *size)
{
    FILE *file = fio_open(path, "rb");
    if (file == NULL) {
        return -1;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        int saved = errno;
        fio_close(file);
        errno = saved;
        return -1;
    }
    long end = ftell(file);
    if (end < 0) {
        int saved = errno;
        fio_close(file);
        errno = saved;
        return -1;
    }
    if ((unsigned long)end > UINT32_MAX) {
        fio_close(file);
        errno = EFBIG;
        return -1;
    }
    *size = (uint32_t)end;
    fio_close(file);
    return 0;
}

/* Header and payload checks on an open image. The caller opens and closes the stream. */
static img_verdict_t check_stream(FILE *file, img_info_t *info)
{
    uint8_t header[FWI_HEADER_SIZE];
    uint8_t chunk[CHUNK_SIZE];

    if (fread(header, 1, sizeof header, file) != sizeof header) {
        if (ferror(file)) {
            info->os_error = errno != 0 ? errno : EIO;
            return IMG_UNREADABLE;
        }
        return IMG_TRUNCATED;
    }
    if (memcmp(header, "FWI1", 4) != 0) {
        return IMG_BAD_MAGIC;
    }
    if (crc32_update(CRC32_INIT, header, 20) != rd_le32(header + 20)) {
        return IMG_BAD_HEADER_CRC;
    }

    info->hw_id = rd_le16(header + 4);
    info->ver_minor = header[6];
    info->ver_major = header[7];
    info->payload_len = rd_le32(header + 8);
    info->load_addr = rd_le32(header + 16);

    if (info->payload_len != info->file_size - FWI_HEADER_SIZE) {
        return IMG_BAD_LENGTH;
    }

    uint32_t crc = CRC32_INIT;
    uint32_t remaining = info->payload_len;
    while (remaining > 0) {
        size_t want = remaining < CHUNK_SIZE ? remaining : CHUNK_SIZE;
        size_t got = fread(chunk, 1, want, file);
        if (got != want) {
            info->os_error = ferror(file) && errno != 0 ? errno : EIO;
            return IMG_UNREADABLE;
        }
        crc = crc32_update(crc, chunk, got);
        remaining -= (uint32_t)got;
    }
    if (crc != rd_le32(header + 12)) {
        return IMG_BAD_PAYLOAD_CRC;
    }
    return IMG_OK;
}

img_verdict_t image_check(const char *path, img_info_t *info)
{
    memset(info, 0, sizeof *info);

    if (file_size(path, &info->file_size) != 0) {
        info->os_error = errno;
        return IMG_UNREADABLE;
    }
    if (info->file_size < FWI_HEADER_SIZE) {
        return IMG_TRUNCATED;
    }

    FILE *file = fio_open(path, "rb");
    if (file == NULL) {
        info->os_error = errno;
        return IMG_UNREADABLE;
    }
    img_verdict_t verdict = check_stream(file, info);
    fio_close(file);
    return verdict;
}

const char *img_verdict_name(img_verdict_t verdict)
{
    static const char *const names[IMG_VERDICT_COUNT] = {
        [IMG_OK] = "ok",
        [IMG_UNREADABLE] = "UNREADABLE",
        [IMG_TRUNCATED] = "TRUNCATED",
        [IMG_BAD_MAGIC] = "BAD MAGIC",
        [IMG_BAD_HEADER_CRC] = "BAD HEADER CRC",
        [IMG_BAD_LENGTH] = "BAD LENGTH",
        [IMG_BAD_PAYLOAD_CRC] = "BAD PAYLOAD CRC",
    };
    return (unsigned)verdict < IMG_VERDICT_COUNT ? names[verdict] : "?";
}
