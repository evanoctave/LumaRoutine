/**
 * @file fwimage.h
 * @brief Reader for the "FWPK" firmware package the build server hands to the flashing station.
 *
 * File layout (all integers little-endian):
 *
 *     offset  size  field
 *     0       4     magic "FWPK"
 *     4       2     format version (currently 1)
 *     6       2     segment count N (1..FW_MAX_SEGMENTS)
 *     8       4     firmware version, 0x00MMmmpp (major, minor, patch)
 *     12      4     entry address
 *     16      4     total file length in bytes
 *     20      4     CRC-32 of bytes 0..19 followed by the whole segment table
 *     24      24*N  segment table, one entry per segment:
 *                     +0  8  name, NUL padded (for example ".text")
 *                     +8  4  load address
 *                     +12 4  offset of the payload from the start of the file
 *                     +16 4  payload length in bytes (> 0)
 *                     +20 4  CRC-32 of the payload
 *     ...           payloads
 *
 * fw_image_parse() validates everything and returns a self-contained copy: the caller may
 * release the file buffer afterwards. All memory comes from the project heap (kit/mem.h).
 */
#ifndef FWIMAGE_H
#define FWIMAGE_H

#include <stddef.h>
#include <stdint.h>

#define FW_MAX_SEGMENTS 16u
#define FW_HEADER_SIZE  24u
#define FW_ENTRY_SIZE   24u

enum fw_status {
    FW_OK = 0,
    FW_ERR_TRUNCATED,    /**< Buffer shorter than the header, the table or the stated length. */
    FW_ERR_MAGIC,        /**< Not an FWPK file.                                                */
    FW_ERR_VERSION,      /**< Unknown format version.                                          */
    FW_ERR_HEADER_CRC,   /**< Header or segment table damaged.                                 */
    FW_ERR_LAYOUT,       /**< Segment count, offset or length does not make sense.             */
    FW_ERR_SEGMENT_CRC,  /**< A payload does not match its CRC.                                */
    FW_ERR_OVERLAP,      /**< Two segments claim overlapping load addresses.                   */
    FW_ERR_NOMEM         /**< Out of memory.                                                   */
};

struct fw_segment {
    char     name[9];     /**< NUL-terminated. */
    uint32_t load_addr;
    uint32_t length;
    uint32_t crc;
    uint8_t *data;        /**< Owned copy of the payload, `length` bytes. */
};

struct fw_image {
    uint32_t           fw_version;
    uint32_t           entry;
    size_t             segment_count;
    struct fw_segment *segments;
};

/**
 * Validate a package and build an in-memory image from it.
 *
 * @param buf          File contents.
 * @param len          Number of bytes in @p buf.
 * @param[out] out     On FW_OK: the new image (release it with fw_image_free()).
 *                     On any error: NULL, and nothing stays allocated.
 * @param[out] bad_segment  If not NULL and the error concerns one segment (FW_ERR_LAYOUT,
 *                     FW_ERR_SEGMENT_CRC, FW_ERR_OVERLAP), receives its index; otherwise
 *                     left untouched.
 */
enum fw_status fw_image_parse(const uint8_t *buf, size_t len, struct fw_image **out,
                              size_t *bad_segment);

/** Release an image and everything it owns. NULL is ignored. */
void fw_image_free(struct fw_image *img);

/** Segment whose load range contains @p addr, or NULL. */
const struct fw_segment *fw_image_find(const struct fw_image *img, uint32_t addr);

/** Sum of all payload lengths. */
size_t fw_image_payload_bytes(const struct fw_image *img);

/** Human-readable text for a status code (never NULL). */
const char *fw_status_text(enum fw_status status);

#endif /* FWIMAGE_H */
