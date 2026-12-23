/*
 * ex06_ip_str.c - solution to exercise 6: a function that returns its one static buffer.
 *
 * Part 1 reproduces the bug (the output differs between compilers, which is the point).
 * Part 2 is the fix; only part 2 decides the exit status.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define IP_STR_MAX 16 /* "255.255.255.255" + terminator */

/* The original: one buffer shared by every call (same shape as inet_ntoa()). */
static const char *ip_str(uint32_t ip)
{
    static char text[IP_STR_MAX];

    snprintf(text, sizeof text, "%u.%u.%u.%u", (unsigned)(ip >> 24) & 0xFFu,
             (unsigned)(ip >> 16) & 0xFFu, (unsigned)(ip >> 8) & 0xFFu, (unsigned)ip & 0xFFu);
    return text;
}

/* The fix: the caller supplies the storage (same shape as inet_ntop()). */
static const char *ip_format(uint32_t ip, char *out, size_t capacity)
{
    snprintf(out, capacity, "%u.%u.%u.%u", (unsigned)(ip >> 24) & 0xFFu,
             (unsigned)(ip >> 16) & 0xFFu, (unsigned)(ip >> 8) & 0xFFu, (unsigned)ip & 0xFFu);
    return out;
}

int main(void)
{
    const uint32_t src = 0xC0000201u; /* 192.0.2.1 */
    const uint32_t dst = 0xC00002FEu; /* 192.0.2.254 */
    char a[IP_STR_MAX];
    char b[IP_STR_MAX];
    char line[64];

    /* Both arguments are the SAME pointer. Which address the buffer holds when printf
     * finally reads it depends on which call ran last, and that order is unspecified. */
    printf("buggy: %s -> %s\n", ip_str(src), ip_str(dst));

    snprintf(line, sizeof line, "%s -> %s", ip_format(src, a, sizeof a),
             ip_format(dst, b, sizeof b));
    printf("fixed: %s\n", line);

    if (strcmp(line, "192.0.2.1 -> 192.0.2.254") != 0) {
        puts("ex06: FAIL");
        return 1;
    }
    puts("ex06: PASS");
    return 0;
}
