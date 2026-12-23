/**
 * @file module_sim.h
 * @brief Host stand-in for the sensor module and the receive thread of the serial link.
 *
 * Blocks handed to module_sim_send() are collected by the "module" thread, which spends a
 * short, varying time writing its EEPROM page and then answers everything it has, back to
 * back, through pusher_on_reply().
 */
#ifndef MODULE_SIM_H
#define MODULE_SIM_H

#include "pusher.h"

#include <stdbool.h>

#define MODULE_SIM_QUEUE 16u

typedef struct {
    pthread_mutex_t mu;
    pthread_cond_t  work;
    pthread_t       thread;
    pusher_t       *owner;
    unsigned        queue[MODULE_SIM_QUEUE];
    unsigned        count;
    unsigned        seed;
    bool            stop;
    uint32_t        checksum;     /* over every byte received */
} module_sim_t;

/** Start the module thread; replies go to @p owner. @return 0 on success. */
int module_sim_start(module_sim_t *m, pusher_t *owner, unsigned seed);
/** Stop and join the module thread. */
void module_sim_stop(module_sim_t *m);
/** A push_send_fn; @p ctx is the module_sim_t. */
int module_sim_send(void *ctx, unsigned block, const uint8_t *data, size_t len);

#endif /* MODULE_SIM_H */
