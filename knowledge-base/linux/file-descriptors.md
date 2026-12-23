---
id: kb-file-descriptors
title: "File descriptors"
type: note
domain: linux
tags: [linux, fd, io, redirection]
difficulty: 2
status: draft
prerequisites: [kb-system-calls]
next: [kb-pipes-and-ipc, kb-epoll-and-io-multiplexing]
verified: false
updated: 2026-12-23
aliases: [fd, open file description]
sources: [tb-6-05-filesystems-and-io, tb-6-06-system-calls]
---

# File descriptors

A **file descriptor** (fd) is a small non-negative integer that a process uses to name something it has open: a file, pipe, socket, terminal or device. By convention 0 is standard input, 1 standard output and 2 standard error. A new descriptor takes the lowest free number.

Three layers decide what is shared:

```text
per process                 system-wide                 filesystem
fd table                    open file description       inode
fd 3 (FD_CLOEXEC) ------->  offset, status flags  --->  the file itself
fd 4 (after dup) -------^   (O_APPEND, O_NONBLOCK)
```

- `dup`, `dup2` and `fork` create more descriptors for the **same** open file description, so they share the offset and status flags.
- A second `open` of the same path creates a **new** description with its own offset.
- The close-on-exec flag belongs to the descriptor. Without it, a descriptor stays open across `exec`.

```c
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    int fd = open("out.log", O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (fd < 0) { perror("open"); return 1; }
    if (dup2(fd, STDOUT_FILENO) < 0) { perror("dup2"); return 1; }
    close(fd);                      /* stdout still refers to the file */
    puts("this line goes to out.log");
    return 0;
}
```

`dup2` clears close-on-exec on the new descriptor, which is what a shell needs for redirection.

Shell redirections are applied left to right:

| Command | Result |
|---|---|
| `cmd >f 2>&1` | stdout and stderr both go to `f` |
| `cmd 2>&1 >f` | stderr goes to the old stdout, only stdout goes to `f` |

List open descriptors with `ls -l /proc/<pid>/fd` or `lsof -p <pid>`; the per-process limit is shown by `ulimit -n`.

## Pitfalls

- Leaking descriptors in an error path; the failure appears much later as `EMFILE` ("Too many open files").
- Closing the same number twice. In a threaded program another thread may already have received that number.
- Retrying `close` after `EINTR` on Linux: the descriptor is already released (see `close(2)`).
- Omitting the mode argument to `open` with `O_CREAT`.
- Mixing `printf` (buffered) with `write` on the same descriptor without `fflush`, giving reordered output.

## Related

- [[system-calls]]
- [[pipes-and-ipc]]
- [[epoll-and-io-multiplexing]]
- [[virtual-filesystem-and-devfs]]
- [[sockets-api]]
- [[shell-essentials]]
