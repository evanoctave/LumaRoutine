---
id: kb-virtual-memory
title: Virtual Memory
type: note
domain: architecture
tags: [mmu, paging, os]
difficulty: 3
status: draft
prerequisites: [kb-memory-hierarchy]
next: [kb-tlb]
verified: false
updated: 2026-12-23
aliases: [paging, page table]
sources: [tb-6-04-virtual-memory]
---

# Virtual Memory

Virtual memory gives each process its own address space; the MMU (Memory Management Unit) translates every virtual address to a physical one using page tables that the operating system maintains. It provides isolation, lets memory be allocated on first use, and lets files and shared libraries be mapped.

Memory is managed in **pages**. Linux on x86-64 commonly uses 4 KiB; macOS on Apple Silicon uses 16 KiB. The offset within a page is not translated:

```text
x86-64, 4 KiB pages, 48-bit virtual address
| 9: level 4 | 9: level 3 | 9: level 2 | 9: level 1 | 12: offset |
```

Each table entry holds a physical frame number plus bits such as present, writable, user-accessible and no-execute.

| Event | Meaning |
|---|---|
| Minor page fault | page can be provided without disk I/O (first touch, already in memory) |
| Major page fault | must be read from disk or swap |
| Invalid access | kernel sends `SIGSEGV` (segmentation fault) |

```c
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    long page = sysconf(_SC_PAGESIZE);   /* POSIX; never hard-code it */
    printf("page size: %ld bytes\n", page);
    return page > 0 ? 0 : 1;
}
```

Compile with `-D_POSIX_C_SOURCE=200809L` under `-std=c11`. Inspect a Linux process with `cat /proc/<pid>/maps`.

Cortex-M has no MMU. Its optional MPU (Memory Protection Unit) sets access permissions on physical regions but translates nothing.

## Pitfalls

- Assuming `malloc` success means physical memory is reserved; Linux overcommits by default and can fail later under memory pressure.
- Comparing pointer values across processes: equal virtual addresses name different memory.
- Real-time code page-faulting on first touch; Linux programs lock and pre-touch memory (`mlockall`).
- Assuming a bad pointer always faults: if it lands in a mapped page, it silently corrupts.

## Related

[[tlb]] · [[memory-hierarchy]] · [[privilege-levels]] · [[shared-memory-and-mmap]] · [[exploit-mitigations]] · [[procedure-debug-segfault]]
