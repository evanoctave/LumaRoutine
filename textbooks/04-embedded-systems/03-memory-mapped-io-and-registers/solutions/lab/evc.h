/**
 * @file evc.h
 * @brief GIVEN -- do not edit. API of the four EVC operations you implement in evc.c.
 *
 * Every function takes the register block as its first parameter; nothing in evc.c may
 * contain an address. Registers are accessed only through bus.h (directly or through your
 * regfield.h helpers).
 */
#ifndef LAB403_EVC_H
#define LAB403_EVC_H

#include <stdbool.h>
#include <stdint.h>

#include "evc_regs.h"

/**
 * Program PRESC, EDGE and FILT in EVC_CTRL.
 * - Valid: presc 0..15, edge EVC_EDGE_RISING/FALLING/BOTH (3 is a reserved encoding),
 *   filt 0..255. If any argument is invalid: return false and perform NO bus access.
 * - Otherwise: exactly one read and one write of CTRL; EN keeps the value it had; return true.
 */
bool evc_configure(evc_regs_t *evc, uint32_t presc, uint32_t edge, uint32_t filt);

/** Set or clear EVC_CTRL.EN; every other bit of CTRL keeps its value. One read, one write. */
void evc_set_enabled(evc_regs_t *evc, bool enabled);

/**
 * Interrupt-handler helper: report which events are pending and acknowledge exactly those.
 * - Exactly one read of STAT.
 * - If no event flag was set: return 0 and do not write.
 * - Otherwise exactly one write of STAT that clears the event flags that were read as 1 and
 *   nothing else; return those flags (a combination of the EVC_STAT_xxxF masks).
 * An event that hardware raises after the read must still be pending when this returns.
 */
uint32_t evc_take_events(evc_regs_t *evc);

/**
 * Acknowledge EVC_LINK flags (rc_w0). Exactly one write, no read; other LINK flags keep
 * their state; reserved bits are written as 0.
 */
void evc_link_ack(evc_regs_t *evc, uint32_t flags);

#endif /* LAB403_EVC_H */
