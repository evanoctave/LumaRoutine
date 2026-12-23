/* A hysteresis gate whose caller provides the storage but not the knowledge. */
#ifndef EX11_GATE_H
#define EX11_GATE_H

#include <stdbool.h>
#include <stdint.h>

#define GATE_STORAGE_SIZE 8

typedef union {
    uint32_t align_;                        /* forces suitable alignment */
    unsigned char bytes_[GATE_STORAGE_SIZE]; /* reserves the space */
} gate_storage;

struct gate; /* opaque */

struct gate *gate_init(gate_storage *mem, int16_t low, int16_t high);
bool gate_update(struct gate *g, int16_t x);

#endif
