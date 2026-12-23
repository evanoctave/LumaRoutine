/* endpoint.c - split "host[:port]" in place. */
#include "endpoint.h"

#include <stdlib.h>
#include <string.h>

int endpoint_split(char *spec, const char **host, int *port, int default_port)
{
    char *colon = strrchr(spec, ':');
    long  value = default_port;

    if (colon != NULL) {
        char *end;

        if (colon[1] == '\0') {
            return -1;                         /* "host:" */
        }
        value = strtol(colon + 1, &end, 10);
        if (*end != '\0' || value < 1 || value > 65535) {
            return -1;
        }
    }
    if (spec[0] == '\0' || colon == spec) {
        return -1;                             /* "" or ":1883" */
    }

    if (colon != NULL) {
        *colon = '\0';
    }
    *host = spec;
    *port = (int)value;
    return 0;
}
