/**
 * @file app.h
 * @brief "One press, one toggle" on the NUCLEO-F446RE pins. Interface for lab task C.
 * DO NOT EDIT. Implement in src/app.c using pins.h and button.h only (no direct mmio calls).
 */
#ifndef LAB_APP_H
#define LAB_APP_H

#include <stdint.h>

/** Configure LD2 and B1 as described in lab.md and reset the application state. LD2 starts off. */
void app_init(void);

/** Call periodically (nominally every millisecond) with the current time. */
void app_poll(uint32_t now_ms);

#endif /* LAB_APP_H */
