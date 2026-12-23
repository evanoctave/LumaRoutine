---
id: kb-thumb-instruction-set
title: Thumb Instruction Set
type: note
domain: architecture
tags: [arm, assembly, thumb]
difficulty: 3
status: draft
prerequisites: [kb-cortex-m-registers]
next: [kb-aapcs-calling-convention]
verified: false
updated: 2026-12-23
aliases: [Thumb, Thumb-2]
sources: [tb-3-03-arm-assembly]
---

# Thumb Instruction Set

Thumb is Arm's compact instruction encoding. With the Thumb-2 extension it mixes 16-bit and 32-bit instructions, and it is the only instruction set a Cortex-M executes (the 32-bit A32 "Arm" encoding is not available).

| Group | Examples |
|---|---|
| Move, constants | `MOV`, `MOVW`, `MOVT`, `LDR r0, =value` (pseudo-instruction) |
| Arithmetic, logic | `ADD`, `SUB`, `MUL`, `SDIV`, `UDIV`, `AND`, `ORR`, `EOR`, `BIC`, `LSL`, `LSR`, `ASR` |
| Bit fields | `UBFX`, `SBFX`, `BFI`, `BFC`, `CLZ`, `RBIT` |
| Load/store | `LDR`, `STR` (`B`, `H` forms), `LDM`, `STM`, `PUSH`, `POP` |
| Compare, branch | `CMP`, `TST`, `B`, `BEQ`, `CBZ`, `BL`, `BX`, `TBB` |
| Conditional block | `IT` (If-Then) covers up to 4 following instructions |
| System | `CPSID i`, `CPSIE i`, `MRS`, `MSR`, `SVC`, `WFI`, `DMB`, `DSB`, `ISB` |

`SDIV`, `IT`, bit-field instructions and many of the above are absent or limited on Armv6-M.

Addressing forms:

```text
LDR r0, [r1, #4]     ; r0 = mem[r1 + 4]
LDR r0, [r1, #4]!    ; r1 += 4, then r0 = mem[r1]   (pre-index)
LDR r0, [r1], #4     ; r0 = mem[r1], then r1 += 4   (post-index)
LDR r0, [r1, r2, LSL #2]   ; word array index
```

A suffix `S` (`ADDS`) updates the flags; `.W` or `.N` forces the 32-bit or 16-bit encoding.

**Thumb bit:** a function address used by `BX`, `BLX` or the vector table has bit 0 set to 1, meaning "Thumb state". The instruction itself sits at the even address.

Inspect compiler output with `arm-none-eabi-objdump -d --no-show-raw-insn firmware.elf`.

## Pitfalls

- Jumping to an address with bit 0 clear raises a UsageFault (invalid state), usually seen as a HardFault.
- "Fixing" a function pointer's odd value by clearing the low bit.
- Assuming one instruction is 4 bytes when computing offsets or patching code.
- Estimating timing from instruction count; loads, branches and flash wait states cost extra cycles.

## Related

[[aapcs-calling-convention]] · [[sheet-arm-thumb-instructions]] · [[pipelining]] · [[binutils-tools]] · [[risc-vs-cisc]]
