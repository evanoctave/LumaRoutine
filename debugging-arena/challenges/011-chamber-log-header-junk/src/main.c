/* chamberlog - host build of the chamber logger: prints the CSV for a canned set of samples.
 * On the controller the same datalog.c writes to the SD card; here it writes to stdout so the
 * output can be inspected and diffed. */
#include "datalog.h"

#include <stdio.h>

#define N_SAMPLES 5

/* Raw samples as the acquisition task delivers them:
 *   door_switch   0/1
 *   chamber_temp  milli-degC from the PT1000 front end
 *   chamber_rh    0.01 %RH from the humidity sensor
 *   heater_duty   per mille of full power, 0..1000 */
static const int32_t k_samples[N_SAMPLES][4] = {
    { 0, 23500, 4120,    0 },
    { 0, 23562, 4118,  200 },
    { 0, 24031, 4102,  500 },
    { 1, 24007, 4391,  500 },
    { 0, 25449, 4127, 1000 },
};

int main(void)
{
    datalog_t dl;
    char      line[160];

    dl_init(&dl);
    if (dl_add_channel(&dl, "door_switch",  "bool", 1000000, 0, 0) != DL_OK ||
        dl_add_channel(&dl, "chamber_temp", "degC",    1000, 0, 2) != DL_OK ||
        dl_add_channel(&dl, "chamber_rh",   "%RH",    10000, 0, 1) != DL_OK ||
        dl_add_channel(&dl, "heater_duty",  "%",     100000, 0, 1) != DL_OK) {
        fprintf(stderr, "chamberlog: channel setup failed\n");
        return 1;
    }

    if (dl_format_header(&dl, line, sizeof line) < 0) {
        fprintf(stderr, "chamberlog: header does not fit\n");
        return 1;
    }
    fputs(line, stdout);

    for (int i = 0; i < N_SAMPLES; i++) {
        if (dl_format_row(&dl, (uint32_t)i * 1000u, k_samples[i], line, sizeof line) < 0) {
            fprintf(stderr, "chamberlog: row %d does not fit\n", i);
            return 1;
        }
        fputs(line, stdout);
    }
    return 0;
}
