---
id: kb-procedure-debug-hardfault
title: "Procedure: debug a Cortex-M HardFault"
type: procedure
domain: debugging
tags: [procedure, hardfault, cortex-m, fault]
difficulty: 4
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [hardfault triage]
sources: [tb-4-09-watchdogs-and-fault-handling, tb-3-02-arm-cortex-m-architecture]
---

# Procedure: debug a Cortex-M HardFault

## When to use
Firmware stops in `HardFault_Handler` (or resets repeatedly and you suspect a fault). HardFault is the Cortex-M catch-all exception; configurable faults escalate to it when not enabled.

## What you need
Debug probe and GDB, the exact `.elf` that is running, the reference manual memory map. Power: 3.3 V board from USB, never mains.

## Decision path
```mermaid
flowchart TD
  A["Halted in HardFault"] --> B["Read CFSR, HFSR, stacked PC"]
  B --> C{"HFSR.FORCED set?"}
  C -->|no| V["Check VECTTBL, vector table"]
  C -->|yes| D{"Which CFSR byte?"}
  D -->|UsageFault| U["Instruction at PC"]
  D -->|BusFault| F{"BFARVALID?"}
  D -->|MemManage| M["MMFAR, MPU, stack"]
  F -->|yes| G["Decode bad address"]
  F -->|no| H["Disable write buffer, rerun"]
```

## Steps
1. **Halt, do not reset.** `target extended-remote :3333`, then `monitor halt`. Healthy capture: the program counter is inside the handler.
2. **Read the fault registers** (addresses are architectural, Cortex-M3/M4):

```text
x/1wx 0xE000ED28   # CFSR   configurable fault status
x/1wx 0xE000ED2C   # HFSR   hard fault status
x/1wx 0xE000ED34   # MMFAR  MemManage fault address
x/1wx 0xE000ED38   # BFAR   bus fault address
```

3. **Find the stacked frame.** At handler entry, bit 2 of LR (the EXC_RETURN value) is 0 for the main stack (`$msp`) and 1 for the process stack (`$psp`). If the handler has already pushed registers, `$msp` has moved; break on the handler's first instruction (`b *HardFault_Handler`) and rerun.
4. **Dump eight words**: `x/8wx $msp` (or `$psp`). Order: R0, R1, R2, R3, R12, LR, PC, xPSR. Healthy: PC lies in flash (or deliberately in RAM) and `info line *0x...` names a source line. Garbage PC means a corrupted stack or a bad function pointer: go to step 6.
5. **Decode CFSR.**

| Bit set | Meaning | Look for |
|---|---|---|
| `PRECISERR` + `BFARVALID` | load/store to bad address | BFAR: null offset, unclocked or wrong peripheral |
| `IMPRECISERR` | buffered write failed; PC is late | set `DISDEFWBUF` in ACTLR (`set *(int*)0xE000E008 \|= 2`), rerun |
| `UNDEFINSTR`, `INVSTATE` | bad code or Thumb bit clear | bad function pointer, erased flash |
| `INVPC` | bad EXC_RETURN or stacked state | stack corruption in a handler |
| `UNALIGNED` | unaligned access trapped | casted pointers, packed data |
| `DIVBYZERO` | only if `DIV_0_TRP` enabled | the divisor |
| `NOCP` | coprocessor disabled | FPU not enabled in startup |
| `STKERR`, `MSTKERR` | fault while stacking | [[procedure-debug-stack-overflow]] |

6. **If PC is useless**, use the stacked LR to find the caller, then set a hardware watchpoint on the corrupted variable ([[gdb-watchpoints-and-breakpoints]]) or bisect ([[bisecting-regressions]]).
7. **Confirm the fix** by reproducing the original trigger. A vanished fault after adding prints is not a fix ([[heisenbugs]]).

`arm-none-eabi-addr2line -f -e firmware.elf <pc>` decodes a PC logged in the field.

## Common dead ends
- Reading PC of the handler instead of the stacked PC.
- Using an `.elf` from a different build.
- CFSR bits are sticky (write 1 to clear); stale bits from an earlier fault mislead.

## Pitfalls
- Without a debugger attached, a fault handler that only loops looks like a hang; log the frame and reset.
- A HardFault with a debugger but no handler symbol may be the default weak handler.

## Related
[[hardfault-debugging]], [[cortex-m-exception-model]], [[cortex-m-stack-frames]], [[sheet-arm-cortex-m-registers]], [[memory-map-cortex-m]], [[memory-corruption-symptoms]]
