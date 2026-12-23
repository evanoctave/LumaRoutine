/* candecode - decode a `candump -L` log of the drive test bench.
 *
 * usage: candecode [LOGFILE]      (reads standard input when no file is given)
 *
 * Decoded frames go to standard output, the totals to standard error.
 */
#include <stdio.h>
#include <string.h>

#include "decode.h"

int main(int argc, char **argv)
{
    decode_stats_t stats;
    FILE          *in = stdin;
    int            rc;

    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--help") == 0)) {
        fprintf(stderr, "usage: %s [LOGFILE]\n", argv[0]);
        return 2;
    }
    if (argc == 2) {
        in = fopen(argv[1], "r");
        if (in == NULL) {
            perror(argv[1]);
            return 1;
        }
    }

    memset(&stats, 0, sizeof stats);
    rc = decode_stream(in, stdout, &stats);
    fflush(stdout);
    decode_print_stats(&stats, stderr);

    if (in != stdin) {
        fclose(in);
    }
    return rc == 0 ? 0 : 1;
}
