/**
 * @file image_check.h
 * @brief Host-side MODEL of what a Cortex-M core does with a flash image at reset, plus the
 *        sanity checks a build pipeline can run on a raw .bin before it is ever flashed.
 *
 * This is a model, not the processor: it implements the reset rule from the ARMv7-M
 * Architecture Reference Manual (section "Reset behavior": SP_main = word 0 with bits [1:0]
 * cleared, PC = word 1 with bit 0 cleared, EPSR.T = bit 0 of word 1) and nothing else.
 * Portable C11, no dynamic allocation.
 */
#ifndef IMAGE_CHECK_H
#define IMAGE_CHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** Number of system exception slots at the start of every Cortex-M vector table. */
#define IMG_SYSTEM_VECTORS 16u

/** Address ranges of the target the image is meant for. */
typedef struct {
    uint32_t flash_base;   /**< address the first image byte is programmed at */
    uint32_t flash_size;   /**< bytes of flash available to the image */
    uint32_t ram_base;     /**< first RAM address */
    uint32_t ram_size;     /**< bytes of RAM */
} img_layout_t;

/** Result of a check. IMG_OK is 0 so a status can be used as a process exit code. */
typedef enum {
    IMG_OK = 0,
    IMG_TOO_SHORT,          /**< fewer than 8 bytes: no stack pointer and reset vector */
    IMG_TOO_BIG,            /**< longer than the flash it must fit in */
    IMG_SP_OUTSIDE_RAM,     /**< word 0 is not in (ram_base, ram_base + ram_size] */
    IMG_SP_MISALIGNED,      /**< word 0 is not a multiple of 8 (AAPCS stack alignment) */
    IMG_RESET_NOT_THUMB,    /**< word 1 has bit 0 clear: the first instruction would fault */
    IMG_RESET_OUTSIDE_IMAGE,/**< word 1 points outside the bytes of this image */
    IMG_VECTOR_NOT_THUMB,   /**< a non-zero exception vector has bit 0 clear */
    IMG_VECTOR_OUTSIDE_IMAGE/**< a non-zero exception vector points outside the image */
} img_status_t;

/** Register state immediately after reset, according to the model. */
typedef struct {
    uint32_t msp;          /**< main stack pointer */
    uint32_t pc;           /**< address of the first instruction (bit 0 cleared) */
    bool     thumb;        /**< EPSR.T; false means the first instruction raises a fault */
} img_reset_state_t;

/** Details filled in by img_validate(). */
typedef struct {
    img_reset_state_t reset;      /**< valid when the image has at least 8 bytes */
    size_t            bad_vector; /**< index of the offending vector for IMG_VECTOR_* results */
    size_t            handlers;   /**< non-zero vectors among entries 2..n_vectors-1 */
} img_report_t;

/**
 * @brief Read one little-endian 32-bit word, independent of host endianness and alignment.
 * @pre offset + 4 <= length of the buffer (checked by the callers in this module).
 */
uint32_t img_read_le32(const uint8_t *image, size_t offset);

/**
 * @brief Apply the reset rule to the first 8 bytes of an image.
 * @return IMG_OK, or IMG_TOO_SHORT when @p len < 8 (then @p out is not written).
 */
img_status_t img_reset_model(const uint8_t *image, size_t len, img_reset_state_t *out);

/**
 * @brief Check that an image could plausibly boot on the given target.
 * @param n_vectors how many vector table entries to check (>= 2); entries beyond the end of the
 *                  image are ignored. Use IMG_SYSTEM_VECTORS for the core exceptions only.
 * @return the FIRST problem found, in the order of the enum; details in @p report.
 */
img_status_t img_validate(const uint8_t *image, size_t len, const img_layout_t *layout,
                          size_t n_vectors, img_report_t *report);

/** @brief One-line English description of a status. Never returns NULL. */
const char *img_status_text(img_status_t status);

#endif /* IMAGE_CHECK_H */
