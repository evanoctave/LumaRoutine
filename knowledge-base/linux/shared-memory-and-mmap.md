---
id: kb-shared-memory-and-mmap
title: "Shared memory and mmap"
type: note
domain: linux
tags: [linux, mmap, shared-memory, ipc]
difficulty: 3
status: draft
prerequisites: [kb-file-descriptors, kb-virtual-memory]
next: [kb-posix-threads]
verified: false
updated: 2026-12-23
aliases: [mmap, shm_open, memory-mapped file]
sources: [tb-6-04-virtual-memory, tb-6-05-filesystems-and-io]
---

# Shared memory and mmap

`mmap` places a file, device or anonymous (zero-filled) memory into a process's virtual address space, so it is accessed with ordinary loads and stores. Pages are brought in on first touch. Processes that map the same object with `MAP_SHARED` see each other's writes: that is **shared memory**.

| Flags | Writes visible to others | Written back to file | Typical use |
|---|---|---|---|
| `MAP_SHARED` with a file | yes | yes | shared state, in-place file update |
| `MAP_PRIVATE` with a file | no (copy-on-write) | no | loading programs and libraries |
| `MAP_SHARED` anonymous | yes, with children | no | parent and child |
| `MAP_PRIVATE` anonymous | no | no | large allocations |

Unrelated processes use a named POSIX object: `shm_open`, `ftruncate` to size it, `mmap`, and `shm_unlink` when done. With glibc older than 2.34, link with `-lrt`.

```c
#define _DEFAULT_SOURCE                     /* for MAP_ANONYMOUS */
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    int *shared = mmap(NULL, sizeof *shared, PROT_READ | PROT_WRITE,
                       MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared == MAP_FAILED) { perror("mmap"); return 1; }

    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) { *shared = 42; _exit(0); }

    if (waitpid(pid, NULL, 0) < 0) { perror("waitpid"); return 1; }
    printf("%d\n", *shared);                /* waitpid ordered the access */
    return munmap(shared, sizeof *shared) != 0;
}
```

Concurrent access needs synchronisation: a semaphore, a mutex with the `PTHREAD_PROCESS_SHARED` attribute, or lock-free atomics.

## Pitfalls

- Comparing the result of `mmap` with `NULL`; failure is `MAP_FAILED`.
- Forgetting `ftruncate` on a new shared object, then receiving `SIGBUS` on first access.
- Storing raw pointers in the region: it may be mapped at a different address in each process. Store offsets.
- Using `volatile` as synchronisation between processes; it orders nothing across cores.
- Passing a file offset that is not a multiple of the page size.
- Assuming a store is on disk. Use `msync` (and check its result) when durability matters.

## Related

- [[pipes-and-ipc]]
- [[virtual-memory]]
- [[posix-threads]]
- [[atomic-operations-and-barriers]]
- [[memory-mapped-io]]
- [[linux-userspace-gpio-i2c-spi]]
