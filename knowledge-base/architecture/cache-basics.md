---
id: kb-cache-basics
title: Cache Basics
type: note
domain: architecture
tags: [cache, performance]
difficulty: 3
status: draft
prerequisites: [kb-memory-hierarchy]
next: [kb-tlb]
verified: false
updated: 2026-12-23
aliases: [CPU cache, cache line]
sources: [tb-3-05-pipelines-caches-and-memory-hierarchy]
---

# Cache Basics

A cache is a small fast memory that keeps recently used blocks of a slower memory. The unit of transfer is the **line** (often 64 bytes on desktop and server CPUs, 32 bytes on Cortex-M7). It works because programs show temporal locality (reuse soon) and spatial locality (use neighbours).

An address splits into three fields:

```text
| tag | set index | line offset |
```

$$\text{sets} = \frac{\text{capacity}}{\text{line size} \times \text{ways}}$$

Worked example: 32 KiB, 8-way, 64-byte lines gives $32768/(64 \times 8) = 64$ sets, so 6 offset bits and 6 index bits.

| Organisation | A line can go | Trade-off |
|---|---|---|
| Direct mapped | one place | fast, conflict misses |
| N-way set associative | N places in one set | usual choice |
| Fully associative | anywhere | costly, used when small |

Write policy: **write-through** updates memory on every store; **write-back** marks the line dirty and writes on eviction.

Miss types: compulsory (first touch), capacity (working set too big), conflict (too many lines map to one set).

Average memory access time: $\text{AMAT} = t_{hit} + \text{miss rate} \times t_{penalty}$. With 1 cycle, 5 % and 100 cycles: 6 cycles.

```c
#include <stddef.h>

#define N 1024

/* Row-major order walks memory sequentially; swapping the loops
   strides N*sizeof(int) bytes per access and misses far more. */
long sum(int m[N][N])
{
    long s = 0;
    for (size_t r = 0; r < N; r++)
        for (size_t c = 0; c < N; c++)
            s += m[r][c];
    return s;
}
```

On microcontrollers: Cortex-M4 has no core cache; STM32F4 has ST's flash accelerator (ART, with small instruction and data caches, RM0390). Cortex-M7 parts can have data caches that [[dma]] bypasses: clean before DMA reads memory, invalidate before the CPU reads what DMA wrote.

## Pitfalls

- False sharing: two threads writing different variables in one line, slowing both.
- Benchmarking a loop whose data fits in cache and extrapolating to large data.
- Invalidating a DMA buffer that shares a line with other variables, discarding their updates.

## Related

[[memory-hierarchy]] · [[tlb]] · [[alignment-requirements]] · [[dma]] · [[atomic-operations-and-barriers]]
