#include <stdio.h>

#include "movavg.h"

int main(void)
{
    struct movavg *f = movavg_acquire(4);
    if (f == NULL) {
        return 1;
    }
    static const int16_t in[] = {100, 104, 96, 100, 300, 100};
    for (size_t i = 0; i < sizeof in / sizeof in[0]; i++) {
        printf("%d -> %d\n", in[i], (int)movavg_push(f, in[i]));
    }
    /* sizeof *f or f->sum here would be a compile error: incomplete type. */
    movavg_release(f);
    return 0;
}
