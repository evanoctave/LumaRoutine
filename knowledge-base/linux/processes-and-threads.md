---
id: kb-processes-and-threads
title: "Processes and threads"
type: note
domain: linux
tags: [linux, process, thread, fork]
difficulty: 2
status: draft
prerequisites: []
next: [kb-posix-threads, kb-signals]
verified: false
updated: 2026-12-23
aliases: [fork and exec, process vs thread]
sources: [tb-6-02-processes-and-threads]
---

# Processes and threads

A **process** is a running program with its own virtual address space and kernel resources (open files, credentials, signal dispositions). A **thread** is one flow of execution inside a process: threads of a process share the address space, so they communicate through ordinary memory, and one bad pointer can take all of them down.

| Shared by threads of one process | Private to each thread |
|---|---|
| Code, globals, heap, mappings | Registers, program counter, stack |
| File descriptor table, working directory | Thread ID (TID), signal mask |
| Signal dispositions (handlers) | `errno`, thread-local variables, scheduling attributes |

On Linux both are "tasks" created by the `clone` family; the process ID (PID) that `getpid` returns is shared by all its threads.

`fork` duplicates the process (pages are shared copy-on-write until written), `exec` replaces the program image, `waitpid` collects the exit status.

```c
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {                         /* child */
        execlp("echo", "echo", "hello from child", (char *)NULL);
        perror("execlp");                   /* reached only on failure */
        _exit(127);
    }
    int status;
    if (waitpid(pid, &status, 0) < 0) { perror("waitpid"); return 1; }
    if (WIFEXITED(status))
        printf("child exit code %d\n", WEXITSTATUS(status));
    return 0;
}
```

A terminated child that has not been waited for is a **zombie**: only its exit status and PID remain. A child whose parent has exited is an **orphan** and is re-parented to init or to a "subreaper" process, which reaps it.

Inspect with `ps -eLf` (one line per thread), `top -H`, and `/proc/<pid>/status`.

## Pitfalls

- Calling `exit` instead of `_exit` in a forked child after a failed `exec`: stdio buffers inherited from the parent are flushed a second time.
- Forking a multithreaded program. The child has only the calling thread, but mutexes keep their locked state. Until `exec`, call only async-signal-safe functions.
- Never calling `wait` in a long-running parent, which accumulates zombies until process creation fails.
- Assuming which of parent and child runs first after `fork`.
- Reading `WEXITSTATUS` without checking `WIFEXITED`: a child killed by a signal has no exit code (use `WIFSIGNALED` and `WTERMSIG`).

## Related

- [[posix-threads]]
- [[file-descriptors]]
- [[signals]]
- [[pipes-and-ipc]]
- [[linux-scheduling]]
- [[tasks-and-threads]]
- [[virtual-memory]]
