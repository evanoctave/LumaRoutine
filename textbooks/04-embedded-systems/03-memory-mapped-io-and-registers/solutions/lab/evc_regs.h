/**
 * @file evc_regs.h
 * @brief REFERENCE SOLUTION. Register definitions for the EVC (event capture unit), the
 *        invented peripheral of lab 4.03, transcribed from the manual extract in lab.md.
 */
#ifndef LAB403_EVC_REGS_H
#define LAB403_EVC_REGS_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    volatile uint32_t       CTRL;      /* 0x00 control register                  (rw)        */
    volatile uint32_t       STAT;      /* 0x04 status register                   (rc_w1, r)  */
    volatile uint32_t       IEN;       /* 0x08 interrupt enable register         (rw)        */
    uint32_t                RESERVED0; /* 0x0C the manual lists nothing here: keep the gap   */
    const volatile uint32_t CAPT;      /* 0x10 capture register                  (r)         */
    volatile uint32_t       LINK;      /* 0x14 link status register              (rc_w0)     */
} evc_regs_t;

/* The compiler re-checks the transcription every build. */
_Static_assert(offsetof(evc_regs_t, CAPT) == 0x10u, "EVC_CAPT must be at offset 0x10");
_Static_assert(offsetof(evc_regs_t, LINK) == 0x14u, "EVC_LINK must be at offset 0x14");
_Static_assert(sizeof(evc_regs_t) == 0x18u, "EVC register block is 0x18 bytes");

/* ---- EVC_CTRL ---------------------------------------------------------------------------- */
#define EVC_CTRL_EN_Pos    0u
#define EVC_CTRL_EN_Msk    (0x1u << EVC_CTRL_EN_Pos)     /* 0x00000001 */
#define EVC_CTRL_PRESC_Pos 4u
#define EVC_CTRL_PRESC_Msk (0xFu << EVC_CTRL_PRESC_Pos)  /* 0x000000F0 */
#define EVC_CTRL_EDGE_Pos  8u
#define EVC_CTRL_EDGE_Msk  (0x3u << EVC_CTRL_EDGE_Pos)   /* 0x00000300 */
#define EVC_CTRL_FILT_Pos  16u
#define EVC_CTRL_FILT_Msk  (0xFFu << EVC_CTRL_FILT_Pos)  /* 0x00FF0000 */

/* ---- EVC_STAT ---------------------------------------------------------------------------- */
#define EVC_STAT_CAPF_Msk  (0x1u << 0) /* rc_w1 */
#define EVC_STAT_OVRF_Msk  (0x1u << 1) /* rc_w1 */
#define EVC_STAT_ERRF_Msk  (0x1u << 2) /* rc_w1 */
#define EVC_STAT_TIMF_Msk  (0x1u << 3) /* rc_w1 */
#define EVC_STAT_BUSY_Msk  (0x1u << 8) /* r     */
/** All event flags of EVC_STAT (the bits evc_take_events() may return and clear). */
#define EVC_STAT_EVENTS_Msk \
    (EVC_STAT_CAPF_Msk | EVC_STAT_OVRF_Msk | EVC_STAT_ERRF_Msk | EVC_STAT_TIMF_Msk)

/* ---- EVC_LINK ---------------------------------------------------------------------------- */
#define EVC_LINK_SYNCF_Msk (0x1u << 0) /* rc_w0 */
#define EVC_LINK_LOSSF_Msk (0x1u << 1) /* rc_w0 */
#define EVC_LINK_FRMF_Msk  (0x1u << 2) /* rc_w0 */
/** All flags of EVC_LINK. */
#define EVC_LINK_FLAGS_Msk (EVC_LINK_SYNCF_Msk | EVC_LINK_LOSSF_Msk | EVC_LINK_FRMF_Msk)

/* ---- EVC_CTRL.EDGE encodings -------------------------------------------------------------- */
#define EVC_EDGE_RISING  0u
#define EVC_EDGE_FALLING 1u
#define EVC_EDGE_BOTH    2u /* 3 is reserved: must never be written */

#endif /* LAB403_EVC_REGS_H */
