---
id: kb-static-keyword
title: "The static keyword"
type: note
domain: c
tags: [static, linkage, storage-duration]
difficulty: 2
status: draft
prerequisites: []
next: [kb-extern-and-linkage]
verified: false
updated: 2026-12-23
aliases: [static]
sources: [tb-1-08-preprocessor-linkage-and-qualifiers, tb-1-03-memory-model-stack-heap-static]
---

# The static keyword

`static` has different effects depending on where it appears: at file scope it controls **visibility** (linkage), inside a function it controls **lifetime** (storage duration).

| Where | Effect |
|---|---|
| File-scope variable or function | internal linkage: the name is private to this translation unit (one `.c` file plus its headers) |
| Block-scope variable | one instance that lives for the whole program; keeps its value between calls; name still local |
| Array parameter `int a[static 4]` | caller promises a non-null pointer to at least 4 elements |
| C++ class member | one per class, not per object |

Objects with static storage duration are zero-initialised if no initialiser is given. In C, an explicit initialiser must be a constant expression.

```c
#include <assert.h>

static int created;                  /* private to this file, starts at 0 */

static int next_id(void)             /* private function */
{
    static int last = 100;           /* initialised once, before main */
    ++created;
    return ++last;
}

static int first_two(const int a[static 2])
{
    return a[0] + a[1];
}

int main(void)
{
    assert(next_id() == 101);
    assert(next_id() == 102);
    assert(created == 2);
    int v[2] = { 1, 2 };
    assert(first_two(v) == 3);
    return 0;
}
```

Make every function and global `static` unless another file needs it: no name collisions, better inlining, and unused ones are reported.

## Pitfalls

- A function with a static local is not reentrant: two threads, or a thread and an interrupt, share the one instance.
- Returning a pointer to a static buffer. The next call overwrites the result the caller is still holding.
- Defining a `static` variable in a header. Every file that includes it gets its own separate copy, so a "shared" flag is never seen by the other side.
- Large static buffers cost random-access memory (RAM) permanently; they appear in `.bss` or `.data`, not on the stack.
- Expecting `static int x = f();` to compile in C. C++ allows it and initialises on first use.

## Related

- [[storage-duration]] — the lifetime categories
- [[extern-and-linkage]] — the opposite of internal linkage
- [[reentrancy]] — why static locals break it
- [[sections-text-data-bss]] — where static objects are stored
- [[inline-functions-c]] — static inline in headers
- [[static-initialization-order]] — the C++ cross-file hazard
