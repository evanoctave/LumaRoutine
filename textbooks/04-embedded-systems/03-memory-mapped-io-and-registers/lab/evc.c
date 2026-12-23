/* evc.c -- TODO(lab) Task 3: implement the four functions documented in evc.h.
 * Use the definitions from evc_regs.h and the helpers from regfield.h. No addresses here. */
#include "evc.h"

#include "regfield.h"

bool evc_configure(evc_regs_t *evc, uint32_t presc, uint32_t edge, uint32_t filt)
{
    (void)evc;
    (void)presc;
    (void)edge;
    (void)filt;
    return false; /* TODO(lab) */
}

void evc_set_enabled(evc_regs_t *evc, bool enabled)
{
    (void)evc;
    (void)enabled; /* TODO(lab) */
}

uint32_t evc_take_events(evc_regs_t *evc)
{
    (void)evc;
    return 0u; /* TODO(lab) */
}

void evc_link_ack(evc_regs_t *evc, uint32_t flags)
{
    (void)evc;
    (void)flags; /* TODO(lab) */
}
