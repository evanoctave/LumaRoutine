---
id: kb-pipelining
title: Instruction Pipelining
type: note
domain: architecture
tags: [pipeline, performance]
difficulty: 3
status: draft
prerequisites: []
next: [kb-cache-basics]
verified: false
updated: 2026-12-23
aliases: [pipeline, pipeline hazards]
sources: [tb-3-05-pipelines-caches-and-memory-hierarchy]
---

# Instruction Pipelining

Pipelining splits instruction execution into stages that work on different instructions at once. It raises throughput (instructions finished per cycle) without making any single instruction finish sooner. Cortex-M3 and M4 have 3 stages (fetch, decode, execute); Cortex-M7 has 6 and can issue two instructions per cycle.

```text
cycle      1   2   3   4   5
instr 1    F   D   E
instr 2        F   D   E
instr 3            F   D   E
```

| Hazard | Cause | Typical remedy |
|---|---|---|
| Structural | two instructions need one unit | stall, duplicate the unit |
| Data | result needed before it is written back | forwarding, else stall (load followed by use) |
| Control | branch target unknown when fetching | branch prediction or speculation; flush on wrong guess |

$$\text{CPI} = \text{CPI}_{ideal} + \text{stall cycles per instruction}$$

$$\text{time} = \text{instructions} \times \text{CPI} \times \text{cycle time}$$

CPI means cycles per instruction. Example: ideal CPI 1, 20 % branches, 10 % of those mispredicted, 15-cycle penalty gives $1 + 0.2 \times 0.1 \times 15 = 1.3$.

Measuring on Cortex-M3/M4: the DWT (Data Watchpoint and Trace) cycle counter.

```c
#include <stdint.h>

#define DEMCR      (*(volatile uint32_t *)0xE000EDFCu)
#define DWT_CTRL   (*(volatile uint32_t *)0xE0001000u)
#define DWT_CYCCNT (*(volatile uint32_t *)0xE0001004u)

void cycles_init(void)
{
    DEMCR |= 1u << 24;     /* TRCENA */
    DWT_CYCCNT = 0;
    DWT_CTRL |= 1u;        /* CYCCNTENA */
}

uint32_t cycles_now(void) { return DWT_CYCCNT; }
```

Subtract two readings as unsigned values. Cortex-M0/M0+ lack this counter, and emulators such as QEMU do not give cycle-accurate timing.

## Pitfalls

- Timing delays by counting instructions in a loop; flash wait states, alignment and optimisation level change it.
- Assuming a peripheral write has taken effect when the next instruction runs; see [[atomic-operations-and-barriers]].
- Rewriting code to be "branchless" without measuring.

## Related

[[thumb-instruction-set]] · [[cache-basics]] · [[interrupt-latency]] · [[risc-vs-cisc]] · [[optimization-levels]]
