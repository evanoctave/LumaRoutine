/* evc.c -- REFERENCE SOLUTION for lab 4.03 (see evc.h for the contracts). */
#include "evc.h"

#include "regfield.h"

bool evc_configure(evc_regs_t *evc, uint32_t presc, uint32_t edge, uint32_t filt)
{
    const uint32_t fields = EVC_CTRL_PRESC_Msk | EVC_CTRL_EDGE_Msk | EVC_CTRL_FILT_Msk;
    uint32_t ctrl;

    /* Validate everything before the first bus access: a half-applied configuration is
     * worse than none. EDGE = 3 fits in the field but is a reserved encoding. */
    if (!field_fits(EVC_CTRL_PRESC_Msk, presc) || edge > EVC_EDGE_BOTH ||
        !field_fits(EVC_CTRL_FILT_Msk, filt)) {
        return false;
    }

    /* One read-modify-write for all three fields instead of three: fewer bus accesses and
     * the peripheral never sees a mixture of old and new settings. */
    ctrl = bus_read32(&evc->CTRL);
    ctrl &= ~fields;
    ctrl |= field_prep(EVC_CTRL_PRESC_Msk, presc) | field_prep(EVC_CTRL_EDGE_Msk, edge) |
            field_prep(EVC_CTRL_FILT_Msk, filt);
    bus_write32(&evc->CTRL, ctrl);
    return true;
}

void evc_set_enabled(evc_regs_t *evc, bool enabled)
{
    (void)reg_field_write(&evc->CTRL, EVC_CTRL_EN_Msk, enabled ? 1u : 0u);
}

uint32_t evc_take_events(evc_regs_t *evc)
{
    /* Sample once. Whatever hardware raises after this instant is not in `pending`, is not
     * written back as 1, and therefore stays pending for the next call. */
    uint32_t pending = bus_read32(&evc->STAT) & EVC_STAT_EVENTS_Msk;

    if (pending != 0u) {
        reg_flags_clear_w1c(&evc->STAT, pending);
    }
    return pending;
}

void evc_link_ack(evc_regs_t *evc, uint32_t flags)
{
    reg_flags_clear_w0c(&evc->LINK, flags, EVC_LINK_FLAGS_Msk);
}
