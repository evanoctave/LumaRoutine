---
id: kb-debug-port-protection
title: "Debug port protection"
type: note
domain: security
tags: [security, firmware, swd, jtag, rdp]
difficulty: 3
status: draft
prerequisites: [kb-swd-and-jtag]
next: [kb-secure-boot]
verified: false
updated: 2026-12-23
aliases: [readout protection, RDP, JTAG lock]
sources: [tb-4-26-firmware-security]
---

# Debug port protection

A Serial Wire Debug (SWD) or JTAG (Joint Test Action Group) port gives full read and write control of a microcontroller. Protecting it means using the chip's readout-protection feature on production units, and knowing exactly what each level destroys or makes permanent.

STM32F446 readout protection (RDP), configured in the flash option bytes (field `RDP` in `FLASH_OPTCR`; reference manual RM0390, embedded flash chapter):

| Level | Option byte | Effect |
|---|---|---|
| 0 | `0xAA` | No protection (factory default) |
| 1 | Any value other than `0xAA` or `0xCC` | Debugger, boot from RAM or system bootloader cannot access main flash. Returning to level 0 **mass-erases** flash |
| 2 | `0xCC` | Debug port disabled, boot restricted to user flash, option bytes frozen. **Irreversible** |

Related but different: sector **write protection** (stops erase and program, not reading) and proprietary code readout protection (PCROP, execute-only sectors).

STM32F4 SWD uses PA13 (SWDIO) and PA14 (SWCLK). Reassigning them as general-purpose pins in firmware is **not protection**: a debugger can connect while the chip is held in reset.

Other vendors use one-time fuses (ESP32 eFuses can disable JTAG; see the ESP-IDF security guide).

Choose by threat model: level 1 keeps field rework possible and stops casual copying. Published research has bypassed readout protection on several microcontroller families with fault injection or other lab techniques, so do not treat it as making a fleet-wide key safe.

## Pitfalls

- Setting level 2 on a development board. The board can never be debugged or re-protected again.
- Locking debug while leaving a serial or update command that dumps memory.
- Forgetting that level 1 to 0 erases firmware and any keys stored in flash (intended, but surprising).
- Applying protection from application code with no test of the resulting update path.

## Related

- [[swd-and-jtag]]
- [[openocd-and-debug-probes]]
- [[secure-boot]]
- [[key-storage-and-secure-elements]]
- [[procedure-recover-unresponsive-board]]
