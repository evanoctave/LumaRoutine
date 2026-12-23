/* ex02_access_algebra.c -- check for exercise 2: apply the access-type rules mechanically.
 *
 * FLAGR: bits 1:0 rw, 3:2 rc_w1, 5:4 rc_w0, 6 rs, 7 t (toggle), 31:8 reserved (read 0).
 * The function below is the whole "bus write" rule set from section 4 of the chapter.
 */
#include <stdint.h>
#include <stdio.h>

struct access {
    uint32_t rw, rc_w1, rc_w0, rs, toggle;
};

static uint32_t bus_write(uint32_t old, uint32_t written, struct access a)
{
    uint32_t next = old;
    next = (next & ~a.rw) | (written & a.rw); /* rw:    takes the written bit   */
    next &= ~(written & a.rc_w1);             /* rc_w1: written 1 clears        */
    next &= ~(~written & a.rc_w0);            /* rc_w0: written 0 clears        */
    next |= written & a.rs;                   /* rs:    written 1 sets          */
    next ^= written & a.toggle;               /* t:     written 1 inverts       */
    return next;
}

int main(void)
{
    const struct access flagr = { .rw = 0x03u, .rc_w1 = 0x0Cu, .rc_w0 = 0x30u, .rs = 0x40u,
                                  .toggle = 0x80u };
    uint32_t reg = 0xB6u;
    int ok;

    printf("start                : 0x%02lX\n", (unsigned long)reg);
    reg = bus_write(reg, 0x5Au, flagr);            /* FLAGR = 0x5A;  */
    printf("after FLAGR = 0x5A   : 0x%02lX\n", (unsigned long)reg);
    ok = (reg == 0xD6u);
    reg = bus_write(reg, reg | 0x04u, flagr);      /* FLAGR |= 0x04; (read, OR, write) */
    printf("after FLAGR |= 0x04  : 0x%02lX\n", (unsigned long)reg);
    ok = ok && (reg == 0x52u);
    return ok ? 0 : 1;
}
