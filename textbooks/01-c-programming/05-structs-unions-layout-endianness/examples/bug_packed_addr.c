/* DELIBERATE BUG, compile-only: see "make warn-packed". */
#include <stdint.h>

struct __attribute__((packed)) frame {
    uint8_t type;
    uint32_t value;
};

uint32_t *leak_member_address(struct frame *f)
{
    return &f->value; /* a uint32_t * that is not 4-byte aligned */
}
