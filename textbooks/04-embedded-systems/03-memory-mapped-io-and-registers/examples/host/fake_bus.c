/* host/fake_bus.c -- HOST-ONLY bus model behind reg_io.h (see fake_bus.h). */
#include "fake_bus.h"

#include <stdbool.h>

#include "../reg_io.h"

#define FB_MAX_DESCRIBED 16u
#define FB_MAX_GATES     4u
#define FB_MAX_RECORDS   64u

struct fb_described {
    const volatile uint32_t *reg;
    struct fb_access access;
};

struct fb_gate {
    uintptr_t first;
    uintptr_t last;
    const volatile uint32_t *enable_reg;
    uint32_t enable_mask;
};

static struct fb_described g_described[FB_MAX_DESCRIBED];
static size_t g_described_count;
static struct fb_gate g_gates[FB_MAX_GATES];
static size_t g_gate_count;
static struct fb_record g_records[FB_MAX_RECORDS];
static size_t g_record_count;

void fb_reset(void)
{
    g_described_count = 0u;
    g_gate_count = 0u;
    g_record_count = 0u;
}

void fb_describe(const volatile uint32_t *reg, struct fb_access access)
{
    for (size_t i = 0u; i < g_described_count; i++) {
        if (g_described[i].reg == reg) {
            g_described[i].access = access;
            return;
        }
    }
    if (g_described_count < FB_MAX_DESCRIBED) {
        g_described[g_described_count].reg = reg;
        g_described[g_described_count].access = access;
        g_described_count++;
    }
}

void fb_clock_gate(const void *block, size_t size, const volatile uint32_t *enable_reg,
                   uint32_t enable_mask)
{
    if (g_gate_count < FB_MAX_GATES && size > 0u) {
        g_gates[g_gate_count].first = (uintptr_t)block;
        g_gates[g_gate_count].last = (uintptr_t)block + (size - 1u);
        g_gates[g_gate_count].enable_reg = enable_reg;
        g_gates[g_gate_count].enable_mask = enable_mask;
        g_gate_count++;
    }
}

void fb_hw_set(volatile uint32_t *reg, uint32_t bits)
{
    *reg |= bits;
}

size_t fb_count(void)
{
    return g_record_count;
}

const struct fb_record *fb_at(size_t index)
{
    return (index < g_record_count) ? &g_records[index] : NULL;
}

void fb_clear_log(void)
{
    g_record_count = 0u;
}

static size_t count_kind(const volatile uint32_t *reg, enum fb_kind kind)
{
    size_t n = 0u;
    for (size_t i = 0u; i < g_record_count; i++) {
        if (g_records[i].reg == reg && g_records[i].kind == kind) {
            n++;
        }
    }
    return n;
}

size_t fb_reads_of(const volatile uint32_t *reg)
{
    return count_kind(reg, FB_READ);
}

size_t fb_writes_of(const volatile uint32_t *reg)
{
    return count_kind(reg, FB_WRITE);
}

static void record(enum fb_kind kind, const volatile uint32_t *reg, uint32_t value)
{
    if (g_record_count < FB_MAX_RECORDS) {
        g_records[g_record_count].kind = kind;
        g_records[g_record_count].reg = reg;
        g_records[g_record_count].value = value;
        g_record_count++;
    }
}

static const struct fb_access *access_of(const volatile uint32_t *reg)
{
    static const struct fb_access all_rw = { .rw = 0xFFFFFFFFu };
    for (size_t i = 0u; i < g_described_count; i++) {
        if (g_described[i].reg == reg) {
            return &g_described[i].access;
        }
    }
    return &all_rw;
}

static bool clock_is_off(const volatile uint32_t *reg)
{
    uintptr_t a = (uintptr_t)reg;
    for (size_t i = 0u; i < g_gate_count; i++) {
        if (a >= g_gates[i].first && a <= g_gates[i].last &&
            (*g_gates[i].enable_reg & g_gates[i].enable_mask) == 0u) {
            return true;
        }
    }
    return false;
}

uint32_t reg_io_trace_read(const volatile uint32_t *reg)
{
    uint32_t value = 0u;
    if (!clock_is_off(reg)) {
        const struct fb_access *a = access_of(reg);
        value = *reg;
        if (a->rc_r != 0u) {
            /* The model owns the storage, so it may write through the const view. */
            *(volatile uint32_t *)(uintptr_t)reg = value & ~a->rc_r;
        }
    }
    record(FB_READ, reg, value);
    return value;
}

void reg_io_trace_write(volatile uint32_t *reg, uint32_t value)
{
    record(FB_WRITE, reg, value);
    if (clock_is_off(reg)) {
        return; /* an unclocked peripheral ignores the write */
    }
    const struct fb_access *a = access_of(reg);
    uint32_t old = *reg;
    uint32_t next = old;
    next = (next & ~a->rw) | (value & a->rw); /* rw:    take the written bit      */
    next &= ~(value & a->rc_w1);              /* rc_w1: a written 1 clears        */
    next &= ~(~value & a->rc_w0);             /* rc_w0: a written 0 clears        */
    next |= (value & a->rs);                  /* rs:    a written 1 sets          */
    next ^= (value & a->toggle);              /* t:     a written 1 inverts       */
    *reg = next;                              /* every other bit keeps its value  */
}
