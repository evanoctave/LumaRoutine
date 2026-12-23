---
id: kb-risc-vs-cisc
title: RISC vs CISC
type: note
domain: architecture
tags: [architecture, isa]
difficulty: 1
status: draft
prerequisites: []
next: [kb-thumb-instruction-set]
verified: false
updated: 2026-12-23
aliases: [RISC, CISC]
sources: [tb-3-01-computer-organization-and-data-representation, tb-3-04-risc-v-architecture-and-assembly]
---

# RISC vs CISC

RISC (Reduced Instruction Set Computer) and CISC (Complex Instruction Set Computer) are two styles of ISA (Instruction Set Architecture). RISC uses simple, regular instructions and only loads and stores touch memory; CISC allows instructions that combine memory access with arithmetic and have many lengths and forms.

| Trait | RISC (Arm, RISC-V) | CISC (x86) |
|---|---|---|
| Memory operands in arithmetic | no (load/store) | yes |
| Instruction length | fixed or two sizes (Thumb-2: 16/32 bit) | variable, 1 to 15 bytes on x86 |
| General registers | usually 16 to 32 | 16 on x86-64 |
| Decoding | simple | complex, translated into internal micro-operations |

The same C statement `counter += 1;` on a memory variable:

```text
x86-64:     add  dword ptr [rip + counter], 1

Thumb:      ldr  r3, =counter
            ldr  r2, [r3]
            adds r2, #1
            str  r2, [r3]
```

Neither form is atomic across cores or interrupts without extra measures (the x86 form needs a `lock` prefix for multicore atomicity).

The distinction is now mostly about the ISA, not the hardware: high-performance x86 cores execute RISC-like micro-operations internally, and Arm includes multi-cycle instructions such as `LDM`. Performance and energy depend far more on microarchitecture, process technology and memory behaviour than on the label.

## Pitfalls

- Assuming one RISC instruction means one clock cycle: loads, branches and divides take more.
- Concluding that shorter assembly is faster.
- Assuming x86 memory ordering or atomicity habits carry over to Arm or RISC-V.
- Treating "Arm" as one instruction set: A32, T32 (Thumb) and A64 are different encodings.

## Related

[[thumb-instruction-set]] · [[pipelining]] · [[arm-cortex-m-overview]] · [[atomic-operations-and-barriers]] · [[compilation-pipeline]]
