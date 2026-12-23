---
id: kb-memory-hierarchy
title: Memory Hierarchy
type: note
domain: architecture
tags: [memory, performance]
difficulty: 2
status: draft
prerequisites: []
next: [kb-cache-basics, kb-virtual-memory]
verified: false
updated: 2026-12-23
aliases: [latency hierarchy]
sources: [tb-3-05-pipelines-caches-and-memory-hierarchy, tb-3-10-performance-analysis-and-optimization]
---

# Memory Hierarchy

The memory hierarchy is the stack of storage levels from small, fast and expensive per byte to large, slow and cheap. Each level holds a working copy of part of the level below, so most accesses run at near the speed of the top levels if the program has locality.

Orders of magnitude for a desktop or server (approximate; they vary by machine and generation):

| Level | Size | Latency |
|---|---|---|
| Registers | under 1 KB of integer registers | within a cycle |
| L1 cache | tens of KiB per core | about 1 ns |
| L2 cache | hundreds of KiB to a few MiB | a few ns |
| L3 cache | several to hundreds of MiB, shared | tens of ns |
| DRAM (main memory) | GiB | about 100 ns |
| SSD (solid-state drive) | hundreds of GB and up | tens to hundreds of microseconds |
| Spinning disk | TB | milliseconds |

A microcontroller hierarchy is flatter: registers, then on-chip SRAM (usually no wait states), then flash (wait states at high clock speeds, hidden partly by a prefetch buffer or accelerator), then external memory. On STM32F4, `FLASH->ACR` latency must be raised before the clock is raised; the required wait states depend on frequency and supply voltage (RM0390 table).

Two-level average access time:

$$t = t_1 + m_1 (t_2 + m_2 t_3)$$

where $m_i$ is the miss rate at level $i$. With 1, 10 and 100 cycles and miss rates 10 % and 20 %: $1 + 0.1 (10 + 0.2 \times 100) = 4$ cycles.

Design consequences:

- Prefer contiguous arrays over pointer-linked structures for traversal.
- Keep hot data together and small.
- Batch small I/O (input/output) operations into large ones.

## Pitfalls

- Using Big-O alone to choose a container: a linear scan of a small array often beats a tree or list (see [[big-o-notation]]).
- Measuring a second run and reporting it as cold-start performance.
- Putting time-critical interrupt code in flash at high wait states and assuming fixed latency.

## Related

[[cache-basics]] · [[virtual-memory]] · [[tlb]] · [[clock-trees-and-plls]] · [[flash-memory-and-wear]] · [[sheet-si-prefixes-and-units]]
