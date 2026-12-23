/* worked_example.c - feed good and hostile messages to the fixed parser. */
#include <stdio.h>

#include "msg.h"

static const char *status_name(msg_status_t st)
{
    switch (st) {
    case MSG_OK:           return "MSG_OK";
    case MSG_ERR_SHORT:    return "MSG_ERR_SHORT";
    case MSG_ERR_TOO_LONG: return "MSG_ERR_TOO_LONG";
    case MSG_ERR_CHECKSUM: return "MSG_ERR_CHECKSUM";
    }
    return "?";
}

static void try_parse(const char *what, const uint8_t *buf, size_t n)
{
    msg_t m = {0};
    msg_status_t st = msg_parse(buf, n, &m);

    printf("%-22s -> %s", what, status_name(st));
    if (st == MSG_OK) {
        printf(" type=%u len=%u \"%.*s\"", (unsigned)m.type, (unsigned)m.len,
               (int)m.len, (const char *)m.payload);
    }
    printf("\n");
}

int main(void)
{
    /* 0x01 + 0x02 + 0x00 + 'o' + 'k' = 0xDD */
    const uint8_t good[] = {0x01, 0x02, 0x00, 'o', 'k', 0xDD};
    const uint8_t bad_sum[] = {0x01, 0x02, 0x00, 'o', 'k', 0x00};
    const uint8_t minus_one[] = {0x01, 0xFF, 0xFF, 'A', 'A', 'A', 'A', 0};
    const uint8_t wraps_u16[] = {0x01, 0xFE, 0xFF, 'B', 'B', 'B', 'B', 0};
    const uint8_t truncated[] = {0x01, 0x20, 0x00, 'x', 0};

    try_parse("valid", good, sizeof good);
    try_parse("bad checksum", bad_sum, sizeof bad_sum);
    try_parse("length 0xFFFF", minus_one, sizeof minus_one);
    try_parse("length 0xFFFE", wraps_u16, sizeof wraps_u16);
    try_parse("length 32, 5 bytes", truncated, sizeof truncated);
    return 0;
}
