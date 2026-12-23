/**
 * @file image.c
 * @brief Ownership conventions and the goto-cleanup pattern: see image.h.
 *
 * All allocation goes through cnt_alloc.h so the tests can count it and inject failures.
 */
#include "image.h"

#include "cnt_alloc.h"

#include <stdio.h>
#include <string.h>

int image_create(const char *name, size_t width, size_t height, struct image **out)
{
    struct image *img = NULL;

    if (out == NULL) {
        return IMAGE_ERR_ARG;
    }
    *out = NULL; /* the caller sees a defined value on every path */
    if (name == NULL || width == 0u || height == 0u) {
        return IMAGE_ERR_ARG;
    }
    if (width > SIZE_MAX / height) {
        return IMAGE_ERR_RANGE; /* width * height would wrap around */
    }

    /* calloc, not malloc: img->name and img->pixels start as NULL, so the cleanup code
     * below may call cnt_free() on them no matter how far construction got. */
    img = cnt_calloc(1, sizeof *img);
    if (img == NULL) {
        goto fail;
    }
    size_t name_len = strlen(name) + 1u; /* + 1 for the terminating NUL */
    img->name = cnt_malloc(name_len);
    if (img->name == NULL) {
        goto fail;
    }
    memcpy(img->name, name, name_len);

    img->pixels = cnt_calloc(width, height); /* calloc re-checks the multiplication */
    if (img->pixels == NULL) {
        goto fail;
    }
    img->width = width;
    img->height = height;

    *out = img; /* ownership moves to the caller here, and only here */
    return IMAGE_OK;

fail:
    image_destroy(img); /* one exit path releases whatever was acquired */
    return IMAGE_ERR_NOMEM;
}

void image_destroy(struct image *img)
{
    if (img == NULL) {
        return;
    }
    cnt_free(img->pixels); /* free(NULL) is a no-op, so partial objects are fine */
    cnt_free(img->name);
    cnt_free(img);
}

int image_describe(const struct image *img, char *buf, size_t buflen)
{
    if (img == NULL || (buf == NULL && buflen != 0u)) {
        return IMAGE_ERR_ARG;
    }
    return snprintf(buf, buflen, "%s: %zux%zu, %zu bytes", img->name, img->width,
                    img->height, img->width * img->height);
}
