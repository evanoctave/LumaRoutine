---
id: kb-tlb
title: Translation Lookaside Buffer
type: note
domain: architecture
tags: [mmu, tlb, performance]
difficulty: 3
status: draft
prerequisites: [kb-virtual-memory, kb-cache-basics]
next: []
verified: false
updated: 2026-12-23
aliases: [TLB]
sources: [tb-6-04-virtual-memory, tb-3-05-pipelines-caches-and-memory-hierarchy]
---

# Translation Lookaside Buffer

The TLB (Translation Lookaside Buffer) is a small cache inside the processor that holds recent virtual-to-physical page translations. Without it every memory access would first need several memory reads to walk the page tables.

```text
virtual address -> TLB hit  -> physical address -> cache / memory
                -> TLB miss -> page-table walk -> fill TLB -> retry
                                walk finds no valid entry -> page fault
```

A TLB miss is not a page fault. The miss is handled by hardware (x86, Arm) or by a software handler (some other architectures) and the page is normally present; a page fault means the operating system must act.

**Reach** is the memory covered without a miss:

$$\text{reach} = \text{entries} \times \text{page size}$$

A hypothetical 64-entry TLB reaches 256 KiB with 4 KiB pages and 128 MiB with 2 MiB huge pages.

Context switches: page tables change, so stale translations must go. Either the TLB is flushed, or entries carry an address-space tag (ASID on Arm, PCID on x86). Changing a mapping on a multicore system requires invalidating the other cores' TLBs too (a "TLB shootdown"). Threads of one process share an address space, so switching between them keeps the translations valid.

Measure on Linux:

```text
perf stat -e dTLB-loads,dTLB-load-misses ./program
```

Event availability depends on the processor and on kernel permissions.

## Pitfalls

- Touching one byte per page across a huge array: almost every access misses even though little data moves.
- Using huge pages for sparse or short-lived data, wasting memory.
- Editing page tables (kernel code) without the required invalidation and barriers.
- Looking for TLB behaviour on a Cortex-M: there is no MMU and so no TLB.

## Related

[[virtual-memory]] · [[cache-basics]] · [[memory-hierarchy]] · [[context-switch]] · [[processes-and-threads]]
