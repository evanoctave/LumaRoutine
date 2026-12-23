/* Observe the host byte order, then serialize independently of it. */
#include <arpa/inet.h> /* htonl, ntohl: POSIX, not ISO C */
#include <stdint.h>
#include <stdio.h>

#include "wire.h"

static void dump(const char *label, const void *p, size_t n)
{
    const unsigned char *b = p; /* any object may be inspected as bytes */
    printf("%-18s", label);
    for (size_t i = 0; i < n; i++) {
        printf(" %02x", (unsigned)b[i]);
    }
    printf("\n");
}

int main(void)
{
    uint32_t x = 0x11223344u;
    uint32_t net = htonl(x);
    uint8_t wire[4];
    put_be32(wire, x);

    dump("x in host memory", &x, sizeof x);
    printf("host is %s-endian\n", *(const unsigned char *)&x == 0x44 ? "little" : "big");
    dump("htonl(x) memory", &net, sizeof net);
    dump("put_be32(x)", wire, sizeof wire);
    printf("get_be32 = 0x%08x, get_le32 = 0x%08x, ntohl(net) = 0x%08x\n",
           (unsigned)get_be32(wire), (unsigned)get_le32(wire), (unsigned)ntohl(net));
    return 0;
}
