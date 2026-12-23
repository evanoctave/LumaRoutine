---
id: kb-memory-corruption-symptoms
title: "Memory corruption symptoms"
type: note
domain: debugging
tags: [debugging, memory, corruption]
difficulty: 3
status: draft
prerequisites: [kb-debugging-method, kb-pointer-arithmetic]
next: [kb-address-sanitizer-output]
verified: false
updated: 2026-12-23
aliases: [memory stomp, heap corruption]
sources: [tb-3-09-debugging-tools-and-methodology, tb-1-03-memory-model-stack-heap-static, tb-1-04-dynamic-memory-management]
---

# Memory corruption symptoms

Memory corruption is a write (or use) of memory that the code does not own at that moment. The damage shows up later, in whatever reads the victim bytes, so the failing line is usually innocent. Suspect it when behaviour is impossible according to the source and changes when unrelated code changes.

## Symptom to suspect

| Symptom | Likely mechanism | First tool |
|---|---|---|
| Crash inside `malloc` or `free`, "corrupted size", "double free" | Heap overflow, double or invalid free | AddressSanitizer |
| Return to a nonsense address, broken backtrace | Stack buffer overflow | ASan, `-fstack-protector-strong` |
| A global changes "by itself" | Neighbouring array overrun, stray pointer, DMA | Watchpoint |
| Value correct until another call, then garbage | Returned pointer to a local; use after free | ASan, `-Wall -Wextra` |
| Fails only with many tasks or deep nesting | Stack overflow into adjacent RAM | High-water mark |
| Occasional wrong bytes under interrupt or DMA load | Unsynchronized shared buffer | Code review, TSan on a host build |
| Appears only when optimized | [[undefined-behavior]] elsewhere | `-fsanitize=undefined` |

## Finding the writer

1. Host: rebuild with `-g -fsanitize=address,undefined` ([[address-sanitizer-output]]), or run [[valgrind-memcheck]].
2. Embedded: move the logic to a host test where possible ([[firmware-testing-strategies]]).
3. On target: find the victim's address in the map file, note what lies just below it ([[map-files]]), and set a watchpoint ([[gdb-watchpoints-and-breakpoints]]).
4. Fill guard words around suspects with a pattern and check them periodically to narrow **when**.

```c
#include <assert.h>
#include <stdint.h>

#define CANARY 0xDEADBEEFu

struct guarded { uint32_t pre; uint8_t buf[32]; uint32_t post; };

void guard_init(struct guarded *g) { g->pre = CANARY; g->post = CANARY; }

void guard_check(const struct guarded *g)
{
    assert(g->pre == CANARY && g->post == CANARY);
}
```

## Pitfalls

- Fixing the victim: adding padding or moving a variable hides the bug.
- Assuming no crash means no corruption.
- Forgetting the terminating null byte when sizing a string buffer ([[c-string-handling]]).
- Letting a DMA transfer write into a stack buffer after the function returned ([[dma]]).
- Size arithmetic that wraps or converts negative to huge ([[integer-overflow-in-c]]).

## Related

- [[memory-safety-vulnerabilities]]
- [[address-sanitizer-output]]
- [[stack-overflow-detection]]
- [[heisenbugs]]
- [[procedure-debug-segfault]]
