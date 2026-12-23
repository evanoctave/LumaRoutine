/* candump.c - parser for `candump -L` log lines. */
#include "candump.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

int candump_parse_line(const char *line, can_frame_t *out)
{
    double        ts = 0.0;
    char          ifname[16];
    char          body[40];
    char         *hash;
    char         *end;
    unsigned long id;
    size_t        ndigits;
    size_t        i;

    if (line == NULL || out == NULL) {
        return -1;
    }
    if (sscanf(line, " (%lf) %15s %39s", &ts, ifname, body) != 3) {
        return -1;
    }

    hash = strchr(body, '#');
    if (hash == NULL || hash == body) {
        return -1;
    }
    *hash = '\0';

    id = strtoul(body, &end, 16);
    if (*end != '\0' || id > 0x1FFFFFFFul) {
        return -1;
    }

    /* Data: an even number of hex digits, at most 8 bytes. "R" (remote frame) is rejected
     * here because it is not a hex digit. */
    ndigits = strlen(hash + 1);
    if (ndigits % 2u != 0u || ndigits / 2u > CAN_MAX_DLC) {
        return -1;
    }

    memset(out, 0, sizeof *out);
    for (i = 0; i < ndigits / 2u; i++) {
        int hi = hex_nibble(hash[1 + 2 * i]);
        int lo = hex_nibble(hash[2 + 2 * i]);

        if (hi < 0 || lo < 0) {
            return -1;
        }
        out->data[i] = (uint8_t)((hi << 4) | lo);
    }
    out->timestamp = ts;
    out->id        = (uint32_t)id;
    out->dlc       = (uint8_t)(ndigits / 2u);
    return 0;
}
