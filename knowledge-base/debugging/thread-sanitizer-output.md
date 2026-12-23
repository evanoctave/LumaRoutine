---
id: kb-thread-sanitizer-output
title: "ThreadSanitizer output"
type: note
domain: debugging
tags: [debugging, tsan, sanitizers, concurrency]
difficulty: 3
status: draft
prerequisites: [kb-sanitizers, kb-race-conditions]
next: [kb-heisenbugs]
verified: false
updated: 2026-12-23
aliases: [TSan report, data race report]
sources: [tb-3-09-debugging-tools-and-methodology, tb-2-07-concurrency-and-multithreading]
---

# ThreadSanitizer output

ThreadSanitizer (TSan) is compile-time instrumentation that reports **data races**: two threads access the same memory, at least one writes, and nothing orders the two accesses. In C11 and C++ that is undefined behaviour. Build and link with `-g -fsanitize=thread`.

## Program and report

```c
#include <pthread.h>

static int hits;

static void *worker(void *arg) { (void)arg; hits++; return 0; }

int main(void)
{
    pthread_t a, b;
    pthread_create(&a, 0, worker, 0);
    pthread_create(&b, 0, worker, 0);
    pthread_join(a, 0);
    pthread_join(b, 0);
    return 0;
}
```

```text
WARNING: ThreadSanitizer: data race
  Read of size 4 at 0x... by thread T2:
    #0 worker t.c:5
  Previous write of size 4 at 0x... by thread T1:
    #0 worker t.c:5
  Location is global 'hits' of size 4
  Thread T2 ... created by main thread at: ...
```

Read it as: the **two conflicting accesses**, the **object**, then how each thread was made. Ask which mutex or atomic was supposed to order these two stacks. If the report lists `mutexes: write M5` on one side only, the other side forgot the lock, or uses a different one.

| Other report | Meaning |
|---|---|
| `lock-order-inversion` | Potential [[deadlock]] |
| `thread leak` | Thread never joined or detached |
| `destroy of a locked mutex` | Lifetime error |

Exit status is 66 by default when something was reported. `TSAN_OPTIONS=halt_on_error=1` stops at the first one.

## Fixes

A mutex around every access (readers included), an atomic for a lone flag or counter, or give one thread sole ownership and pass messages ([[queues-and-message-passing]]).

## Pitfalls

- Silence is not proof: only interleavings and paths that ran are analysed.
- A data-race-free program can still have logic races (check, unlock, then act).
- `volatile` does not remove the race ([[volatile-keyword]]).
- Some Linux kernels with high address-space randomization make older TSan runtimes abort with "unexpected memory mapping"; `setarch -R ./prog` works around it.
- Large slowdown and memory growth; timing-dependent tests may need longer timeouts.

## Related

- [[sanitizers]]
- [[race-conditions]]
- [[cpp-atomics-and-memory-order]]
- [[procedure-find-data-race]]
- [[posix-threads]]
