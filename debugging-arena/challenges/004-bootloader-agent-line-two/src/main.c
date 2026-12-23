/* fwagent - runs the loader on the PC and feeds it a recorded serial session.
 *
 * usage: fwagent SESSION      (one request frame per line, hex bytes; '#' starts a comment)
 */
#include <stdio.h>

#include "loader.h"
#include "proto.h"

int main(int argc, char **argv)
{
    static loader_t loader;
    char     line[600];
    uint8_t  bytes[PROTO_MAX_PAYLOAD + 4u];
    unsigned number = 0;
    FILE    *in;

    if (argc != 2) {
        fprintf(stderr, "usage: %s SESSION\n", argv[0]);
        return 2;
    }
    in = fopen(argv[1], "r");
    if (in == NULL) {
        perror(argv[1]);
        return 1;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    loader_init(&loader);

    while (fgets(line, sizeof line, in) != NULL) {
        frame_t frame;
        reply_t reply;
        int     n;

        if (line[0] == '#') {
            printf("%s", line);
            continue;
        }
        n = proto_parse_hex(line, bytes, sizeof bytes);
        if (n == 0) {
            continue;
        }
        if (n < 0 || proto_decode(bytes, (size_t)n, &frame) != 0) {
            printf("bad frame\n");
            continue;
        }
        loader_dispatch(&loader, frame.cmd, frame.payload, frame.len, &reply);
        printf("%3u  cmd 0x%02X  len %3u  -> status %u", ++number, frame.cmd, frame.len,
               reply.status);
        for (unsigned i = 0; i < reply.len; i++) {
            printf(" %02X", reply.data[i]);
        }
        printf("\n");
    }
    fclose(in);
    printf("%u commands, %u pages written, %u errors\n", (unsigned)loader.commands_seen,
           (unsigned)loader.pages_written, (unsigned)loader.errors);
    return 0;
}
