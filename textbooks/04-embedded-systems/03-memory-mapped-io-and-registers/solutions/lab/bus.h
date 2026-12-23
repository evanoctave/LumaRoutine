/**
 * @file bus.h
 * @brief GIVEN -- do not edit. The only two functions through which lab code may touch a
 *        register.
 *
 * In this lab everything is built for the host with -DBUS_SIM, so the accesses go to the
 * register simulator (regsim.c), which records them and applies access types. Built without
 * BUS_SIM (for a real target) the same two functions are a single load and a single store.
 */
#ifndef LAB403_BUS_H
#define LAB403_BUS_H

#include <stdint.h>

#ifdef BUS_SIM
uint32_t regsim_bus_read(const volatile uint32_t *reg);
void     regsim_bus_write(volatile uint32_t *reg, uint32_t value);
#endif

/** Exactly one 32-bit read of *reg. */
static inline uint32_t bus_read32(const volatile uint32_t *reg)
{
#ifdef BUS_SIM
    return regsim_bus_read(reg);
#else
    return *reg;
#endif
}

/** Exactly one 32-bit write of *reg. */
static inline void bus_write32(volatile uint32_t *reg, uint32_t value)
{
#ifdef BUS_SIM
    regsim_bus_write(reg, value);
#else
    *reg = value;
#endif
}

#endif /* LAB403_BUS_H */
