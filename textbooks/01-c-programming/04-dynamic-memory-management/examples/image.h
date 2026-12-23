/**
 * @file image.h
 * @brief A small module whose only job here is to show ownership conventions in an API.
 *
 * Two conventions appear side by side:
 *   - image_create()   callee-allocates: the function allocates, the CALLER becomes the owner
 *                      and must call image_destroy() exactly once.
 *   - image_describe() caller-allocates: the caller supplies the buffer and its size; the
 *                      function never allocates and nothing changes hands.
 *
 * Licence: MIT (see repository LICENSE).
 */
#ifndef IMAGE_H
#define IMAGE_H

#include <stddef.h>
#include <stdint.h>

/** An 8-bit greyscale image. Owns `name` and `pixels`. */
struct image {
    char *name;      /**< owned, NUL-terminated copy of the caller's string */
    uint8_t *pixels; /**< owned, width * height bytes, row-major, zero-initialised */
    size_t width;
    size_t height;
};

enum image_status {
    IMAGE_OK = 0,
    IMAGE_ERR_ARG = -1,   /**< NULL argument or zero dimension */
    IMAGE_ERR_RANGE = -2, /**< width * height does not fit in size_t */
    IMAGE_ERR_NOMEM = -3  /**< an allocation failed; nothing was leaked */
};

/**
 * Create an image filled with zeros.
 *
 * @param name   borrowed for the duration of the call; the image stores its own copy.
 * @param out    receives the new image on success. Ownership transfers to the caller, who
 *               must release it with image_destroy(). On failure *out is set to NULL and
 *               there is nothing to release.
 * @return IMAGE_OK or a negative image_status.
 */
int image_create(const char *name, size_t width, size_t height, struct image **out);

/** Release an image and everything it owns. image_destroy(NULL) does nothing. */
void image_destroy(struct image *img);

/**
 * Write a one-line description into the caller's buffer (always NUL-terminated if
 * @p buflen > 0). Never allocates.
 *
 * @return the number of characters the full description needs, excluding the NUL - the
 *         snprintf convention, so a return value >= @p buflen means the text was truncated.
 *         Negative on a NULL argument.
 */
int image_describe(const struct image *img, char *buf, size_t buflen);

#endif /* IMAGE_H */
