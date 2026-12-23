/* proto.c - frame decoding. */
#include "proto.h"

#include <stdlib.h>
#include <string.h>

int proto_decode(const uint8_t *bytes, size_t count, frame_t *out)
{
    uint8_t sum;
    size_t  len;

    if (count < 4 || bytes[0] != PROTO_SOF) {
        return -1;
    }
    len = bytes[2];
    if (len > PROTO_MAX_PAYLOAD || count != len + 4u) {
        return -1;
    }
    sum = (uint8_t)(bytes[1] + bytes[2]);
    for (size_t i = 0; i < len; i++) {
        sum = (uint8_t)(sum + bytes[3 + i]);
    }
    if (sum != bytes[3 + len]) {
        return -1;
    }
    out->cmd = bytes[1];
    out->len = (uint8_t)len;
    memcpy(out->payload, bytes + 3, len);
    return 0;
}

int proto_parse_hex(const char *line, uint8_t *bytes, size_t capacity)
{
    size_t n = 0;

    for (;;) {
        char *end;
        unsigned long v;

        line += strspn(line, " \t\r\n");
        if (*line == '\0') {
            return (int)n;
        }
        v = strtoul(line, &end, 16);
        if (end == line || v > 0xFFu || n == capacity) {
            return -1;
        }
        bytes[n++] = (uint8_t)v;
        line = end;
    }
}
