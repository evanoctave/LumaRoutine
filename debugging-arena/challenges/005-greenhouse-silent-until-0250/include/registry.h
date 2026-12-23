/**
 * @file registry.h
 * @brief The controller's sensors and outputs, looked up by the names used in plan files.
 */
#ifndef REGISTRY_H
#define REGISTRY_H

#include <stddef.h>

typedef struct {
    const char *name;
    int         value;      /**< temperature in tenths of a degree Celsius */
} sensor_t;

typedef struct output output_t;

struct output {
    const char *name;
    void (*drive)(output_t *self, int on);  /**< switches the hardware */
    int      pin;
    int      on;            /**< last state driven */
    unsigned switches;      /**< number of state changes, for relay wear */
};

#define REG_SENSORS 2u
#define REG_OUTPUTS 4u

typedef struct {
    sensor_t sensors[REG_SENSORS];
    output_t outputs[REG_OUTPUTS];
} registry_t;

typedef enum { REG_SENSOR, REG_OUTPUT } reg_kind_t;

void registry_init(registry_t *reg);

/**
 * Look a device up by name.
 *
 * @param slot  address of the pointer variable that receives the device: a `sensor_t *`
 *              for REG_SENSOR, an `output_t *` for REG_OUTPUT. Untouched on failure.
 * @return 0 on success, -1 when no device of that kind has that name.
 */
int registry_resolve(registry_t *reg, reg_kind_t kind, const char *name, void *slot);

#endif /* REGISTRY_H */
