---
id: kb-posix-threads
title: "POSIX threads"
type: note
domain: linux
tags: [linux, pthreads, mutex, condition-variable, concurrency]
difficulty: 3
status: draft
prerequisites: [kb-processes-and-threads]
next: [kb-epoll-and-io-multiplexing]
verified: false
updated: 2026-12-23
aliases: [pthreads]
sources: [tb-6-02-processes-and-threads, tb-2-07-concurrency-and-multithreading]
---

# POSIX threads

**POSIX threads** (pthreads) is the standard C interface for threads and their synchronisation on Linux and macOS. Unsynchronised access to the same object from two threads, where at least one writes, is a data race and undefined behaviour.

| Need | Functions |
|---|---|
| Start, wait, detach | `pthread_create`, `pthread_join`, `pthread_detach` |
| Mutual exclusion | `pthread_mutex_lock`, `pthread_mutex_unlock` |
| Wait for a condition | `pthread_cond_wait`, `pthread_cond_signal`, `pthread_cond_broadcast` |
| One-time setup | `pthread_once` |

These functions return an **error number**; they do not set `errno`.

```c
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t ready_cv = PTHREAD_COND_INITIALIZER;
static bool ready;

static void *producer(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&lock);
    ready = true;                       /* change state under the lock */
    pthread_cond_signal(&ready_cv);
    pthread_mutex_unlock(&lock);
    return NULL;
}

int main(void)
{
    pthread_t t;
    int rc = pthread_create(&t, NULL, producer, NULL);
    if (rc != 0) { fprintf(stderr, "create: %s\n", strerror(rc)); return 1; }

    pthread_mutex_lock(&lock);
    while (!ready)                      /* loop: spurious wakeups happen */
        pthread_cond_wait(&ready_cv, &lock);
    pthread_mutex_unlock(&lock);

    pthread_join(t, NULL);
    puts("ready");
    return 0;
}
```

Build with `gcc -std=c11 -pthread`. Find races with `-fsanitize=thread`.

`pthread_cond_wait` releases the mutex and sleeps atomically, then re-acquires it before returning. The condition variable holds no memory of past signals; the predicate (`ready`) is the state.

## Pitfalls

- `if` instead of `while` around the wait.
- Signalling without having changed the predicate under the same mutex, causing a lost wakeup.
- Passing the address of a loop variable or a local that dies before the thread reads it.
- Neither joining nor detaching a thread, which leaks its resources.
- Taking two locks in different orders on different paths (deadlock).
- Using `volatile` instead of a mutex or C11 atomics.

## Related

- [[processes-and-threads]]
- [[race-conditions]]
- [[deadlock]]
- [[mutex-vs-semaphore]]
- [[producer-consumer]]
- [[thread-sanitizer-output]]
- [[snippet-pthread-mutex-condvar]]
