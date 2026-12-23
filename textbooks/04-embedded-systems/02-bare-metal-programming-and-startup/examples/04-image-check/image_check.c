/* image_check.c - see image_check.h. A host-side model; nothing here runs on the target. */
#include "image_check.h"

uint32_t img_read_le32(const uint8_t *image, size_t offset)
{
    /* Assemble from bytes: no unaligned access, no dependence on the host's byte order. */
    return (uint32_t)image[offset]
         | ((uint32_t)image[offset + 1u] << 8)
         | ((uint32_t)image[offset + 2u] << 16)
         | ((uint32_t)image[offset + 3u] << 24);
}

img_status_t img_reset_model(const uint8_t *image, size_t len, img_reset_state_t *out)
{
    if (len < 8u) {
        return IMG_TOO_SHORT;
    }
    uint32_t word0 = img_read_le32(image, 0u);
    uint32_t word1 = img_read_le32(image, 4u);
    out->msp   = word0 & 0xFFFFFFFCu;       /* the core forces SP to a multiple of 4 */
    out->pc    = word1 & 0xFFFFFFFEu;       /* instructions are at even addresses    */
    out->thumb = (word1 & 1u) != 0u;        /* bit 0 becomes the T bit of EPSR       */
    return IMG_OK;
}

/* True when the code address `addr` (bit 0 already cleared) lies inside the image's bytes. */
static bool inside_image(uint32_t addr, const img_layout_t *layout, size_t len)
{
    return addr >= layout->flash_base && (uint64_t)addr < (uint64_t)layout->flash_base + len;
}

img_status_t img_validate(const uint8_t *image, size_t len, const img_layout_t *layout,
                          size_t n_vectors, img_report_t *report)
{
    report->bad_vector = 0u;
    report->handlers = 0u;

    if (img_reset_model(image, len, &report->reset) != IMG_OK) {
        return IMG_TOO_SHORT;
    }
    if (len > layout->flash_size) {
        return IMG_TOO_BIG;
    }

    /* A full-descending stack may start exactly at the end of RAM, but not at its first byte. */
    uint32_t word0 = img_read_le32(image, 0u);
    uint64_t ram_end = (uint64_t)layout->ram_base + layout->ram_size;
    if (word0 <= layout->ram_base || (uint64_t)word0 > ram_end) {
        return IMG_SP_OUTSIDE_RAM;
    }
    if ((word0 % 8u) != 0u) {
        return IMG_SP_MISALIGNED;
    }

    if (!report->reset.thumb) {
        return IMG_RESET_NOT_THUMB;
    }
    if (!inside_image(report->reset.pc, layout, len)) {
        return IMG_RESET_OUTSIDE_IMAGE;
    }

    /* Remaining vectors: 0 means "reserved / not used"; anything else must be a Thumb function
     * address inside this image. */
    for (size_t i = 2u; i < n_vectors && (i + 1u) * 4u <= len; i++) {
        uint32_t v = img_read_le32(image, i * 4u);
        if (v == 0u) {
            continue;
        }
        report->handlers++;
        if ((v & 1u) == 0u) {
            report->bad_vector = i;
            return IMG_VECTOR_NOT_THUMB;
        }
        if (!inside_image(v & 0xFFFFFFFEu, layout, len)) {
            report->bad_vector = i;
            return IMG_VECTOR_OUTSIDE_IMAGE;
        }
    }
    return IMG_OK;
}

const char *img_status_text(img_status_t status)
{
    switch (status) {
    case IMG_OK:                   return "OK";
    case IMG_TOO_SHORT:            return "image shorter than 8 bytes: no initial SP and reset vector";
    case IMG_TOO_BIG:              return "image does not fit in flash";
    case IMG_SP_OUTSIDE_RAM:       return "initial stack pointer (word 0) is not inside RAM";
    case IMG_SP_MISALIGNED:        return "initial stack pointer (word 0) is not 8-byte aligned";
    case IMG_RESET_NOT_THUMB:      return "reset vector (word 1) has bit 0 clear: not a Thumb address";
    case IMG_RESET_OUTSIDE_IMAGE:  return "reset vector (word 1) points outside the image";
    case IMG_VECTOR_NOT_THUMB:     return "an exception vector has bit 0 clear";
    case IMG_VECTOR_OUTSIDE_IMAGE: return "an exception vector points outside the image";
    }
    return "unknown status";
}
