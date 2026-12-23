/**
 * @file demo.h
 * @brief Shared declarations for the Cortex-M3 memory-model demo (QEMU lm3s6965evb).
 */
#ifndef DEMO_H
#define DEMO_H

#include <stdint.h>

/** Stands in for any piece of long-lived firmware state. */
struct control_state {
    uint32_t setpoint_rpm;
    uint32_t limit_rpm;
    uint32_t enabled;
    uint32_t fault_count;
};

extern struct control_state g_control;

/* Symbols created by link.ld. They have addresses but no storage: only &symbol is
 * meaningful, which is why they are declared as arrays of unknown size. */
extern uint32_t _sidata[]; /**< load address of .data (in flash)        */
extern uint32_t _sdata[];  /**< run address of .data: start (in RAM)    */
extern uint32_t _edata[];  /**< run address of .data: end               */
extern uint32_t _sbss[];   /**< start of .bss                           */
extern uint32_t _ebss[];   /**< end of .bss                             */
extern uint32_t _sstack[]; /**< lowest address of the stack region      */
extern uint32_t _estack[]; /**< one past the highest: initial SP        */

#define STACK_PAINT 0xDEADBEEFu /**< pattern written to unused stack words */

void demo_exit(void);

#endif /* DEMO_H */
