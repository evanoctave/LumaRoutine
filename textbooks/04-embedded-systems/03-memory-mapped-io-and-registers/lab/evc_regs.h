/**
 * @file evc_regs.h
 * @brief Register definitions for the EVC (event capture unit) -- an INVENTED peripheral
 *        that exists only in this lab. Its "reference manual" is the extract in ../lab.md.
 *
 * TODO(lab) Task 1: make this header agree with the manual extract.
 *   - The struct must put every register at the offset the manual gives (tests check
 *     offsetof() and sizeof).
 *   - Every _Pos / _Msk below must have the value the bit table gives. They are all 0 now.
 *   - A register the manual marks read-only must be impossible to assign to from driver
 *     code: `make test` also checks that tests/must_not_compile.c does NOT compile.
 * Keep the names: the tests and evc.c use them.
 */
#ifndef LAB403_EVC_REGS_H
#define LAB403_EVC_REGS_H

#include <stdint.h>

typedef struct {
    volatile uint32_t CTRL; /* control register         */
    volatile uint32_t STAT; /* status register          */
    volatile uint32_t IEN;  /* interrupt enable register */
    volatile uint32_t CAPT; /* capture register          TODO(lab): offset? qualifiers? */
    volatile uint32_t LINK; /* link status register      */
} evc_regs_t;

/* ---- EVC_CTRL ---------------------------------------------------------------------------- */
#define EVC_CTRL_EN_Pos    0u /* TODO(lab) */
#define EVC_CTRL_EN_Msk    0u /* TODO(lab) */
#define EVC_CTRL_PRESC_Pos 0u /* TODO(lab) */
#define EVC_CTRL_PRESC_Msk 0u /* TODO(lab) */
#define EVC_CTRL_EDGE_Pos  0u /* TODO(lab) */
#define EVC_CTRL_EDGE_Msk  0u /* TODO(lab) */
#define EVC_CTRL_FILT_Pos  0u /* TODO(lab) */
#define EVC_CTRL_FILT_Msk  0u /* TODO(lab) */

/* ---- EVC_STAT ---------------------------------------------------------------------------- */
#define EVC_STAT_CAPF_Msk  0u /* TODO(lab) */
#define EVC_STAT_OVRF_Msk  0u /* TODO(lab) */
#define EVC_STAT_ERRF_Msk  0u /* TODO(lab) */
#define EVC_STAT_TIMF_Msk  0u /* TODO(lab) */
#define EVC_STAT_BUSY_Msk  0u /* TODO(lab) */
/** All event flags of EVC_STAT (the bits evc_take_events() may return and clear). */
#define EVC_STAT_EVENTS_Msk 0u /* TODO(lab) */

/* ---- EVC_LINK ---------------------------------------------------------------------------- */
#define EVC_LINK_SYNCF_Msk 0u /* TODO(lab) */
#define EVC_LINK_LOSSF_Msk 0u /* TODO(lab) */
#define EVC_LINK_FRMF_Msk  0u /* TODO(lab) */
/** All flags of EVC_LINK. */
#define EVC_LINK_FLAGS_Msk 0u /* TODO(lab) */

/* ---- EVC_CTRL.EDGE encodings -------------------------------------------------------------- */
#define EVC_EDGE_RISING  0u
#define EVC_EDGE_FALLING 1u
#define EVC_EDGE_BOTH    2u /* 3 is reserved: must never be written */

#endif /* LAB403_EVC_REGS_H */
