/* registry.c - the fixed set of devices on the controller board. */
#include "registry.h"

#include <stdio.h>
#include <string.h>

static void relay_drive(output_t *self, int on)
{
    printf("    relay  pin %2d  %-12s %s\n", self->pin, self->name, on ? "ON" : "off");
}

static void siren_drive(output_t *self, int on)
{
    printf("    SIREN  pin %2d  %-12s %s\n", self->pin, self->name,
           on ? "SOUNDING" : "quiet");
}

void registry_init(registry_t *reg)
{
    static const char *const sensor_names[REG_SENSORS] = { "bench_temp", "prop_temp" };
    static const struct {
        const char *name;
        void (*drive)(output_t *, int);
        int pin;
    } board[REG_OUTPUTS] = {
        { "bench_heater", relay_drive, 4 },
        { "prop_mat",     relay_drive, 5 },
        { "fan",          relay_drive, 6 },
        { "siren",        siren_drive, 12 },
    };

    memset(reg, 0, sizeof *reg);
    for (size_t i = 0; i < REG_SENSORS; i++) {
        reg->sensors[i].name = sensor_names[i];
    }
    for (size_t i = 0; i < REG_OUTPUTS; i++) {
        reg->outputs[i].name  = board[i].name;
        reg->outputs[i].drive = board[i].drive;
        reg->outputs[i].pin   = board[i].pin;
    }
}

int registry_resolve(registry_t *reg, reg_kind_t kind, const char *name, void *slot)
{
    if (kind == REG_SENSOR) {
        for (size_t i = 0; i < REG_SENSORS; i++) {
            if (strcmp(reg->sensors[i].name, name) == 0) {
                *(sensor_t **)slot = &reg->sensors[i];
                return 0;
            }
        }
    } else {
        for (size_t i = 0; i < REG_OUTPUTS; i++) {
            if (strcmp(reg->outputs[i].name, name) == 0) {
                *(output_t **)slot = &reg->outputs[i];
                return 0;
            }
        }
    }
    return -1;
}
