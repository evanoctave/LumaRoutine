/*
 * ub_null_check.c - DELIBERATE UNDEFINED BEHAVIOUR. Not part of `make`.
 *
 * The pointer is dereferenced before it is tested. After the dereference the
 * compiler may assume p != NULL and delete the test.
 */
#include <stddef.h>
#include <stdio.h>

struct device {
    int flags;
    int id;
};

__attribute__((noinline)) int device_check(const struct device *p)
{
    int flags = p->flags; /* BUG: dereference first ... */
    (void)flags;
    if (p == NULL) {      /* ... test second */
        return -1;
    }
    return 0;
}

int main(void)
{
    const struct device *volatile none = NULL;

    printf("device_check(NULL) = %d\n", device_check(none));
    return 0;
}
