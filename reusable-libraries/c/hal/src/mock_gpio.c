#include "eos/hal/mock/gpio.h"

#include <string.h>

/* The electrical model: who decides the level of the line. */
static bool line_level(const eos_hal_mock_gpio_pin_t *p)
{
    if (p->cfg.dir == EOS_HAL_GPIO_OUTPUT) {
        if (p->cfg.drive == EOS_HAL_GPIO_PUSH_PULL) {
            return p->latch; /* contention with an external driver is not modelled */
        }
        if (!p->latch) {
            return false; /* open drain pulling low beats everything */
        }
    }
    if (p->driven) {
        return p->drive_level;
    }
    return p->cfg.pull == EOS_HAL_GPIO_PULL_UP;
}

static void log_change(eos_hal_mock_gpio_t *m, uint32_t pin, bool was_configured, bool before)
{
    bool after = line_level(&m->pins[pin]);
    if (!was_configured || after == before) {
        return;
    }
    if (m->log_count == EOS_HAL_MOCK_GPIO_LOG) {
        m->log_dropped++;
        return;
    }
    m->log[m->log_count].pin = pin;
    m->log[m->log_count].level = after;
    m->log_count++;
}

static void set_external(eos_hal_mock_gpio_t *m, uint32_t pin, bool driven, bool level)
{
    eos_hal_mock_gpio_pin_t *p = &m->pins[pin];
    bool before = line_level(p);
    p->driven = driven;
    p->drive_level = level;
    log_change(m, pin, p->configured, before);
}

static eos_status_t op_configure(void *ctx, uint32_t pin, const eos_hal_gpio_config_t *cfg)
{
    eos_hal_mock_gpio_t *m = ctx;
    if (pin >= EOS_HAL_MOCK_GPIO_PINS) {
        return EOS_ERR_RANGE;
    }
    eos_hal_mock_gpio_pin_t *p = &m->pins[pin];
    bool was = p->configured;
    bool before = line_level(p);
    p->cfg = *cfg;
    p->configured = true;
    log_change(m, pin, was, before);
    return EOS_OK;
}

static eos_status_t set_latch(eos_hal_mock_gpio_t *m, uint32_t pin, bool level, bool invert)
{
    if (pin >= EOS_HAL_MOCK_GPIO_PINS) {
        return EOS_ERR_RANGE;
    }
    eos_hal_mock_gpio_pin_t *p = &m->pins[pin];
    if (!p->configured || p->cfg.dir != EOS_HAL_GPIO_OUTPUT) {
        return EOS_ERR_STATE;
    }
    bool before = line_level(p);
    p->latch = invert ? !p->latch : level;
    log_change(m, pin, true, before);
    return EOS_OK;
}

static eos_status_t op_write(void *ctx, uint32_t pin, bool level)
{
    return set_latch(ctx, pin, level, false);
}

static eos_status_t op_toggle(void *ctx, uint32_t pin)
{
    return set_latch(ctx, pin, false, true);
}

static eos_status_t op_read(void *ctx, uint32_t pin, bool *level)
{
    eos_hal_mock_gpio_t *m = ctx;
    if (pin >= EOS_HAL_MOCK_GPIO_PINS) {
        return EOS_ERR_RANGE;
    }
    eos_hal_mock_gpio_pin_t *p = &m->pins[pin];
    if (!p->configured) {
        return EOS_ERR_STATE;
    }
    if (p->script != NULL && p->script_pos < p->script_len) {
        set_external(m, pin, true, p->script[p->script_pos++]);
    }
    *level = line_level(p);
    return EOS_OK;
}

static const eos_hal_gpio_ops_t mock_ops = { op_configure, op_write, op_read, op_toggle };

eos_status_t eos_hal_mock_gpio_init(eos_hal_mock_gpio_t *m)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    memset(m, 0, sizeof *m);
    return EOS_OK;
}

eos_hal_gpio_t eos_hal_mock_gpio_iface(eos_hal_mock_gpio_t *m)
{
    eos_hal_gpio_t h = { m != NULL ? &mock_ops : NULL, m };
    return h;
}

eos_status_t eos_hal_mock_gpio_drive(eos_hal_mock_gpio_t *m, uint32_t pin, bool level)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    if (pin >= EOS_HAL_MOCK_GPIO_PINS) {
        return EOS_ERR_RANGE;
    }
    set_external(m, pin, true, level);
    return EOS_OK;
}

eos_status_t eos_hal_mock_gpio_release(eos_hal_mock_gpio_t *m, uint32_t pin)
{
    if (m == NULL) {
        return EOS_ERR_ARG;
    }
    if (pin >= EOS_HAL_MOCK_GPIO_PINS) {
        return EOS_ERR_RANGE;
    }
    m->pins[pin].script = NULL;
    set_external(m, pin, false, false);
    return EOS_OK;
}

eos_status_t eos_hal_mock_gpio_script(eos_hal_mock_gpio_t *m, uint32_t pin, const bool *levels,
                                      size_t n)
{
    if (m == NULL || levels == NULL || n == 0u) {
        return EOS_ERR_ARG;
    }
    if (pin >= EOS_HAL_MOCK_GPIO_PINS) {
        return EOS_ERR_RANGE;
    }
    m->pins[pin].script = levels;
    m->pins[pin].script_len = n;
    m->pins[pin].script_pos = 0u;
    return EOS_OK;
}

eos_status_t eos_hal_mock_gpio_level(const eos_hal_mock_gpio_t *m, uint32_t pin, bool *level)
{
    if (m == NULL || level == NULL) {
        return EOS_ERR_ARG;
    }
    if (pin >= EOS_HAL_MOCK_GPIO_PINS) {
        return EOS_ERR_RANGE;
    }
    if (!m->pins[pin].configured) {
        return EOS_ERR_STATE;
    }
    *level = line_level(&m->pins[pin]);
    return EOS_OK;
}
