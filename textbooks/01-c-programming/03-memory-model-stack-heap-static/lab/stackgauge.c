/*
 * stackgauge.c - LAB SKELETON. Every function below is a stub that compiles but is wrong.
 * Replace each TODO(lab) with your implementation of the contract in stackgauge.h.
 */
#include "stackgauge.h"

sg_status_t sg_init(sg_stack_t *s, uint8_t *lo, size_t size)
{
    /* TODO(lab): validate the arguments and fill in *s. */
    (void)s;
    (void)lo;
    (void)size;
    return SG_ERR_ARG;
}

void sg_paint(const sg_stack_t *s, const uint8_t *sp)
{
    /* TODO(lab): paint [lo, sp) only, after clamping sp to the region. */
    (void)s;
    (void)sp;
}

size_t sg_high_water(const sg_stack_t *s)
{
    /* TODO(lab): think about which end to scan from, and why the other end is wrong. */
    (void)s;
    return 0;
}

size_t sg_headroom(const sg_stack_t *s)
{
    /* TODO(lab) */
    (void)s;
    return 0;
}

sg_status_t sg_check(const sg_stack_t *s, size_t min_headroom)
{
    /* TODO(lab) */
    (void)s;
    (void)min_headroom;
    return SG_ERR_ARG;
}
