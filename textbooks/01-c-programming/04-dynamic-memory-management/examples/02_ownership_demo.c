/**
 * @file 02_ownership_demo.c
 * @brief Using the two ownership conventions of image.h from the caller's side.
 * Build and run:  make run-ownership
 */
#include "cnt_alloc.h"
#include "image.h"

#include <stdio.h>

int main(void)
{
    struct image *img = NULL;

    /* Callee-allocates: after a successful call this function owns `img`. */
    int rc = image_create("thermal", 32, 24, &img);
    if (rc != IMAGE_OK) {
        fprintf(stderr, "image_create failed: %d\n", rc);
        return 1;
    }
    printf("live allocations after create : %ld\n", cnt_live());

    /* Caller-allocates: the buffer is ours (here: on the stack); nothing changes hands. */
    char text[48];
    int need = image_describe(img, text, sizeof text);
    printf("describe -> \"%s\" (needs %d chars)\n", text, need);

    char tiny[10];
    need = image_describe(img, tiny, sizeof tiny);
    printf("describe -> \"%s\" (needs %d chars, buffer holds %zu: truncated)\n", tiny, need,
           sizeof tiny - 1u);

    /* A rejected request must leave nothing behind and must not hand out a pointer. */
    struct image *bad = NULL;
    rc = image_create("impossible", SIZE_MAX, 2, &bad);
    printf("create(SIZE_MAX x 2) -> %d, pointer is %s\n", rc, bad == NULL ? "NULL" : "set");

    image_destroy(img); /* the owner releases, exactly once */
    img = NULL;
    printf("live allocations after destroy: %ld\n", cnt_live());
    return cnt_live() == 0 ? 0 : 1;
}
