/**
 * @file fwscan.h
 * @brief Release-archive scanner: checks every firmware image file in a directory.
 *
 * Image file layout ("FWI1"), all integers little-endian:
 *
 *   offset  size  field
 *        0     4  magic "FWI1"
 *        4     2  hardware id
 *        6     1  version, minor
 *        7     1  version, major
 *        8     4  payload length in bytes
 *       12     4  CRC-32 of the payload
 *       16     4  load address
 *       20     4  CRC-32 of bytes 0..19
 *       24     -  payload
 */
#ifndef FWSCAN_H
#define FWSCAN_H

#include <stddef.h>
#include <stdint.h>

#define FWI_HEADER_SIZE 24u
#define FWI_SUFFIX ".fwi"

typedef enum {
    IMG_OK = 0,
    IMG_UNREADABLE,      /**< the file could not be opened or read (see img_info_t.os_error) */
    IMG_TRUNCATED,       /**< shorter than a header */
    IMG_BAD_MAGIC,
    IMG_BAD_HEADER_CRC,
    IMG_BAD_LENGTH,      /**< header's payload length disagrees with the file size */
    IMG_BAD_PAYLOAD_CRC,
    IMG_VERDICT_COUNT
} img_verdict_t;

/** What the scanner learned about one image. Fields are valid as far as the check got. */
typedef struct img_info {
    uint16_t hw_id;
    uint8_t ver_major;
    uint8_t ver_minor;
    uint32_t payload_len;
    uint32_t load_addr;
    uint32_t file_size;
    int os_error; /**< errno of the failed call when the verdict is IMG_UNREADABLE, else 0 */
} img_info_t;

/** Totals of one directory scan. */
typedef struct scan_summary {
    unsigned long total;
    unsigned long by_verdict[IMG_VERDICT_COUNT];
} scan_summary_t;

/** Called once per image, in file-name order. */
typedef void (*scan_report_fn)(const char *name, img_verdict_t verdict, const img_info_t *info,
                               void *ctx);

/**
 * Check one image file completely (header, length, payload CRC).
 * @param info never NULL; zeroed first, then filled as far as the check gets.
 */
img_verdict_t image_check(const char *path, img_info_t *info);

/**
 * Check every "*.fwi" file directly inside @p dir, in file-name order.
 *
 * @param report  optional per-image callback
 * @param summary never NULL; receives the totals
 * @return 0 when the directory was scanned (whatever the verdicts), -1 when the directory
 *         could not be read or memory ran out (errno says why).
 */
int scan_directory(const char *dir, scan_report_fn report, void *ctx, scan_summary_t *summary);

/** Short printable name of a verdict. */
const char *img_verdict_name(img_verdict_t verdict);

#endif /* FWSCAN_H */
