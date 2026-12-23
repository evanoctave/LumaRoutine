/* gpsbridge - host build of the tracker's GPS bridge.
 *
 * usage: gpsbridge [CAPTURE]      (reads standard input when no file is given)
 *
 * Replays a capture of the receiver's serial output through the same code that runs on the
 * tracker. Records go to standard output, the counters to standard error.
 */
#include <stdio.h>
#include <string.h>

#include "bridge.h"

int main(int argc, char **argv)
{
    bridge_t bridge;
    char     line[256];
    FILE    *in = stdin;

    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--help") == 0)) {
        fprintf(stderr, "usage: %s [CAPTURE]\n", argv[0]);
        return 2;
    }
    if (argc == 2) {
        in = fopen(argv[1], "r");
        if (in == NULL) {
            perror(argv[1]);
            return 1;
        }
    }

    bridge_init(&bridge);
    while (fgets(line, sizeof line, in) != NULL) {
        bridge_feed(&bridge, line, stdout);
    }
    fflush(stdout);
    bridge_report(&bridge, stderr);

    if (in != stdin) {
        fclose(in);
    }
    return 0;
}
