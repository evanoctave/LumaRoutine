/** @file faults.h
 *  Latched drive faults. Any thread may set or clear a fault.
 */
#ifndef FAULTS_H
#define FAULTS_H

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    FAULT_OVERCURRENT = 0,
    FAULT_OVERTEMP,
    FAULT_LINK_LOST,
    FAULT_COUNT
} fault_code_t;

typedef struct {
    uint32_t     num;                   /**< 1, 2, 3, ... over all faults */
    fault_code_t code;
    bool         active;
} fault_event_t;

/** Told about every change. Runs on the thread that made it, without the table lock held,
 *  so it may query the table. */
typedef void (*fault_listener_fn)(void *ctx, const fault_event_t *ev);

typedef struct {
    pthread_mutex_t   lock;
    uint32_t          active;           /**< bit per fault_code_t */
    uint32_t          transitions;
    fault_listener_fn listener;
    void             *ctx;
} faults_t;

int      faults_init(faults_t *f, fault_listener_fn listener, void *ctx);
/** @return true if this call changed the state of @p code. */
bool     faults_set(faults_t *f, fault_code_t code, bool active);
uint32_t faults_active(faults_t *f);
uint32_t faults_transitions(faults_t *f);

#endif /* FAULTS_H */
