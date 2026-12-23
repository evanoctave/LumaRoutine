/* regsim.c -- GIVEN, do not edit. Host-side register simulator (see regsim.h). */
#include "regsim.h"

#include "bus.h"

#define REGSIM_MAX_REGS 16u

struct regsim_entry {
    const volatile uint32_t *reg;
    struct regsim_access access;
    size_t reads;
    size_t writes;
    uint32_t last_write;
    void (*after_read)(void);
};

static struct regsim_entry g_regs[REGSIM_MAX_REGS];
static size_t g_reg_count;
static size_t g_total;

static struct regsim_entry *entry_of(const volatile uint32_t *reg)
{
    for (size_t i = 0u; i < g_reg_count; i++) {
        if (g_regs[i].reg == reg) {
            return &g_regs[i];
        }
    }
    if (g_reg_count < REGSIM_MAX_REGS) {
        struct regsim_entry *e = &g_regs[g_reg_count++];
        e->reg = reg;
        e->access.rw = 0xFFFFFFFFu;
        e->access.rc_w1 = 0u;
        e->access.rc_w0 = 0u;
        e->reads = 0u;
        e->writes = 0u;
        e->last_write = 0u;
        e->after_read = NULL;
        return e;
    }
    return NULL; /* table full: the access is still performed, just not tracked */
}

/* The simulator owns the storage behind every register, including read-only ones. */
static volatile uint32_t *storage(const volatile uint32_t *reg)
{
    return (volatile uint32_t *)(uintptr_t)reg;
}

void regsim_reset(void)
{
    g_reg_count = 0u;
    g_total = 0u;
}

void regsim_describe(const volatile uint32_t *reg, struct regsim_access access)
{
    struct regsim_entry *e = entry_of(reg);
    if (e != NULL) {
        e->access = access;
    }
}

void regsim_hw_set(const volatile uint32_t *reg, uint32_t bits)
{
    *storage(reg) |= bits;
}

void regsim_hw_write(const volatile uint32_t *reg, uint32_t value)
{
    *storage(reg) = value;
}

void regsim_after_next_read(const volatile uint32_t *reg, void (*hook)(void))
{
    struct regsim_entry *e = entry_of(reg);
    if (e != NULL) {
        e->after_read = hook;
    }
}

size_t regsim_reads(const volatile uint32_t *reg)
{
    const struct regsim_entry *e = entry_of(reg);
    return (e != NULL) ? e->reads : 0u;
}

size_t regsim_writes(const volatile uint32_t *reg)
{
    const struct regsim_entry *e = entry_of(reg);
    return (e != NULL) ? e->writes : 0u;
}

size_t regsim_total_accesses(void)
{
    return g_total;
}

uint32_t regsim_last_write(const volatile uint32_t *reg)
{
    const struct regsim_entry *e = entry_of(reg);
    return (e != NULL) ? e->last_write : 0u;
}

uint32_t regsim_bus_read(const volatile uint32_t *reg)
{
    struct regsim_entry *e = entry_of(reg);
    uint32_t value = *reg;

    g_total++;
    if (e != NULL) {
        e->reads++;
        if (e->after_read != NULL) {
            void (*hook)(void) = e->after_read;
            e->after_read = NULL; /* one shot */
            hook();               /* hardware changes the register after the value was sampled */
        }
    }
    return value;
}

void regsim_bus_write(volatile uint32_t *reg, uint32_t value)
{
    struct regsim_entry *e = entry_of(reg);
    uint32_t next = *reg;

    g_total++;
    if (e == NULL) {
        *reg = value;
        return;
    }
    e->writes++;
    e->last_write = value;
    next = (next & ~e->access.rw) | (value & e->access.rw); /* rw    */
    next &= ~(value & e->access.rc_w1);                     /* rc_w1 */
    next &= ~(~value & e->access.rc_w0);                    /* rc_w0 */
    *reg = next;
}
