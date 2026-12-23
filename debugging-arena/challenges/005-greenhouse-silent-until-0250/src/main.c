/* greenctl - PC build of the greenhouse controller, fed from a recorded sensor trace.
 *
 * usage: greenctl PLAN TRACE      (trace lines: HH:MM,bench,prop in tenths of a degree)
 */
#include <stdio.h>

#include "control.h"

int main(int argc, char **argv)
{
    static registry_t registry;
    static plan_t     plan;
    char  line[80];
    FILE *trace;

    if (argc != 3) {
        fprintf(stderr, "usage: %s PLAN TRACE\n", argv[0]);
        return 2;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    registry_init(&registry);
    if (plan_load(&plan, &registry, argv[1]) != 0) {
        return 1;
    }
    trace = fopen(argv[2], "r");
    if (trace == NULL) {
        perror(argv[2]);
        return 1;
    }
    printf("%zu rules loaded\n", plan.count);

    while (fgets(line, sizeof line, trace) != NULL) {
        int hour, minute, bench, prop;

        if (sscanf(line, "%d:%d,%d,%d", &hour, &minute, &bench, &prop) != 4) {
            continue;
        }
        registry.sensors[0].value = bench;
        registry.sensors[1].value = prop;
        printf("%02d:%02d bench %d.%d  prop %d.%d\n", hour, minute, bench / 10, bench % 10,
               prop / 10, prop % 10);
        control_step(&plan);
    }
    fclose(trace);
    printf("trace finished\n");
    return 0;
}
