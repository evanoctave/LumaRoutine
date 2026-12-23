/*
 * 01_object_model.c - objects, addresses, & and *.
 *
 * An object is a run of bytes with an address. A pointer is an object whose value is the
 * address of another object. This program prints both so you can see that nothing else is
 * going on.
 */
#include <stdio.h>

/* Print the bytes of any object, lowest address first. Reading an object through an
 * `unsigned char *` is always allowed (C11 6.5p7), which is what makes this legal. */
static void dump_bytes(const char *label, const void *obj, size_t n)
{
    const unsigned char *p = obj;

    printf("%-3s at %p, %zu bytes:", label, (void *)p, n);
    for (size_t i = 0; i < n; i++) {
        printf(" %02x", (unsigned)p[i]);
    }
    printf("\n");
}

int main(void)
{
    int   x  = 0x11223344;
    int  *p  = &x;  /* p holds the address of x      */
    int **pp = &p;  /* pp holds the address of p     */

    printf("sizeof(int)=%zu  sizeof(int *)=%zu  sizeof(char *)=%zu  sizeof(int **)=%zu\n",
           sizeof(int), sizeof(int *), sizeof(char *), sizeof(int **));

    dump_bytes("x", &x, sizeof x);
    dump_bytes("p", &p, sizeof p);
    dump_bytes("pp", &pp, sizeof pp);

    printf("&x = %p   p  = %p   *p   = 0x%x\n", (void *)&x, (void *)p, (unsigned)*p);
    printf("&p = %p   pp = %p   **pp = 0x%x\n", (void *)&p, (void *)pp, (unsigned)**pp);

    *p = 0x55667788; /* write to x without naming x */
    printf("after *p = 0x55667788:   x = 0x%x\n", (unsigned)x);

    **pp = 0x0badcafe; /* two hops: pp -> p -> x */
    printf("after **pp = 0x0badcafe: x = 0x%x\n", (unsigned)x);

    /* Same address, different pointer type: the type decides how many bytes one
     * dereference reads and how they are interpreted. */
    const unsigned char *b = (const unsigned char *)&x;
    printf("(void *)b == (void *)p: %d,  *b = 0x%02x,  *p = 0x%x\n",
           (const void *)b == (const void *)p, (unsigned)*b, (unsigned)*p);

    return 0;
}
