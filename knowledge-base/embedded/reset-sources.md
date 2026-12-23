---
id: kb-reset-sources
title: Reset Sources
type: note
domain: embedded
tags: [reset, rcc, diagnostics]
difficulty: 2
status: draft
prerequisites: []
next: [kb-watchdog-timers]
verified: false
updated: 2026-12-23
aliases: [reset cause, reset flags]
sources: [tb-4-02-bare-metal-programming-and-startup, tb-4-09-watchdogs-and-fault-handling]
---

# Reset Sources

A reset returns the core and most peripherals to their documented initial state and restarts execution from the vector table. The **reset source** says why it happened, and it is the first piece of evidence when a device "randomly restarts".

## STM32F446 flags in `RCC_CSR` (Reset and Clock Control, control/status register)

| Bit | Cause | Usual suspect |
|---|---|---|
| `PORRSTF` | Power-on or power-down reset | Power was removed |
| `BORRSTF` | Brown-out reset (also set at power-on) | Supply dip |
| `PINRSTF` | NRST pin | Button, debug probe, external supervisor |
| `SFTRSTF` | Software reset (`NVIC_SystemReset()`) | Intentional reboot, fault handler |
| `IWDGRSTF` | Independent watchdog | Hang |
| `WWDGRSTF` | Window watchdog | Timing violation |
| `LPWRRSTF` | Illegal low-power mode entry (option-byte controlled) | Configuration |

Flags accumulate across resets until software writes `RMVF`. Read them once, early in boot, save them, then clear.

Internal reset sources also pull the NRST pin, so `PINRSTF` is usually set together with the real cause. Decode the specific causes first:

```c
#include <stdint.h>

typedef enum { RST_UNKNOWN, RST_POWER, RST_BROWNOUT, RST_IWDG, RST_WWDG,
               RST_SOFTWARE, RST_LOWPOWER, RST_PIN } reset_cause_t;

typedef struct {
    uint32_t por, bor, iwdg, wwdg, sft, lpwr, pin; /* bit masks */
} reset_masks_t;

/* Pure function: pass RCC->CSR and the RCC_CSR_* masks from the device header. */
reset_cause_t decode_reset(uint32_t csr, const reset_masks_t *m)
{
    if (csr & m->por)  return RST_POWER;    /* before bor: both set at power-on */
    if (csr & m->bor)  return RST_BROWNOUT;
    if (csr & m->iwdg) return RST_IWDG;
    if (csr & m->wwdg) return RST_WWDG;
    if (csr & m->sft)  return RST_SOFTWARE;
    if (csr & m->lpwr) return RST_LOWPOWER;
    if (csr & m->pin)  return RST_PIN;      /* last: accompanies the others */
    return RST_UNKNOWN;
}
```

## Pitfalls

- Never clearing the flags, so an old watchdog reset is reported forever.
- Testing `PINRSTF` first and blaming the reset button for everything.
- Assuming RAM is zero after reset. A warm reset leaves SRAM contents in place (useful for a crash record in a `.noinit` section, after validating it with a magic value and checksum). After power loss it is garbage.
- Assuming external chips were reset too. An I2C sensor may still be mid-transaction.
- A bootloader that clears the flags before the application can read them.

## Related

- [[watchdog-timers]]
- [[brown-out-detection]]
- [[startup-code]]
- [[hardfault-debugging]]
- [[bootloaders]]
- [[procedure-recover-unresponsive-board]]
