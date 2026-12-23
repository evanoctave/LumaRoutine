---
id: kb-storage-duration
title: "Storage duration and lifetime"
type: note
domain: c
tags: [memory, lifetime, stack, heap]
difficulty: 2
status: draft
prerequisites: [kb-static-keyword]
next: [kb-malloc-free-rules]
verified: false
updated: 2026-12-23
aliases: [lifetime, automatic storage, static storage]
sources: [tb-1-03-memory-model-stack-heap-static]
---

# Storage duration and lifetime

Storage duration is the rule for when an object's memory comes into existence and when it stops. Using an object outside its lifetime is undefined behavior even if the bytes still appear to hold the old value. It is separate from scope, which is where a *name* is visible.

| Duration | Created / destroyed | Usual location | Initial value if none given |
|---|---|---|---|
| Static (file scope, or `static` local) | whole program | `.data`, `.bss`, `.rodata` | zero |
| Automatic (locals, parameters) | entry to the block / exit from it | register or stack | indeterminate |
| Allocated (`malloc` family) | allocation / `free` | heap | indeterminate (`calloc`: all bits zero) |
| Thread (`_Thread_local`) | thread lifetime | per-thread storage | zero |

The "usual location" column is what compilers and linker scripts typically do, not what the C standard requires.

```c
#include <stdlib.h>

int total;                        /* static: zero before main */

int *make_counter(void)
{
    int local = 0;                /* automatic: gone at return */
    int *p = malloc(sizeof *p);   /* allocated: outlives this call */
    if (p != NULL) {
        *p = local;
    }
    return p;                     /* caller must free it */
}
```

A compound literal such as `(struct cfg){ .baud = 9600 }` has automatic duration inside a function and static duration at file scope.

## Pitfalls

- Returning, or storing in a long-lived structure, the address of a local. Typical symptom: the value is right until the next function call overwrites that stack area.
- Keeping a pointer to a variable declared in an inner block after the closing brace.
- Handing a stack buffer to direct memory access (DMA) or an asynchronous driver and returning before the transfer finishes.
- Assuming uninitialised locals are zero because a debug build happened to show zero.
- Large local arrays or deep recursion overflowing a small task or interrupt stack. There is often no diagnostic on a microcontroller.
- Allocating on the heap in firmware without a bound on fragmentation and failure handling.

## Related

- [[static-keyword]] — requesting static duration
- [[malloc-free-rules]] — managing allocated objects
- [[sections-text-data-bss]] — where static objects go
- [[startup-code]] — what zeroes .bss and copies .data
- [[stack-usage-analysis]] — bounding automatic storage
- [[memory-corruption-symptoms]] — how lifetime bugs show up
