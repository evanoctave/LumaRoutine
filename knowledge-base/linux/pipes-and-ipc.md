---
id: kb-pipes-and-ipc
title: "Pipes and inter-process communication"
type: note
domain: linux
tags: [linux, ipc, pipe, fifo, unix-socket]
difficulty: 3
status: draft
prerequisites: [kb-file-descriptors, kb-processes-and-threads]
next: [kb-shared-memory-and-mmap]
verified: false
updated: 2026-12-23
aliases: [IPC, pipe, FIFO, unix domain socket]
sources: [tb-6-02-processes-and-threads, tb-6-05-filesystems-and-io]
---

# Pipes and inter-process communication

**Inter-process communication** (IPC) moves data or events between processes, which do not share memory by default. The basic tool is the **pipe**: a one-way in-kernel byte stream with a read end and a write end.

| Mechanism | Shape | Use when |
|---|---|---|
| Pipe (`pipe`) | byte stream, one way | parent and child, shell `a | b` |
| FIFO (`mkfifo`) | pipe with a path name | unrelated processes, simple one-way feed |
| Unix domain socket | stream or datagram, two way | local client and server; can pass descriptors (`SCM_RIGHTS`) |
| POSIX message queue (`mq_open`) | discrete prioritised messages | message boundaries without framing (not on macOS) |
| Shared memory | raw bytes | large or high-rate data; you add synchronisation |
| Signal | a number | notification only |
| TCP/UDP on loopback | network socket | the peer may later move to another host |

Pipe rules (`pipe(7)`):

- `read` returns 0 (end of file) only when **every** copy of the write end is closed.
- Writing with no reader raises `SIGPIPE`, or fails with `EPIPE` if that signal is ignored.
- Writes of at most `PIPE_BUF` bytes are not interleaved with other writers (4096 on Linux; POSIX guarantees at least 512).
- A full pipe blocks the writer. Linux's default capacity is 16 pages (65536 bytes with 4 KiB pages).

```c
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    int p[2];                               /* p[0] read, p[1] write */
    if (pipe(p) < 0) { perror("pipe"); return 1; }
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {
        close(p[0]);
        _exit(write(p[1], "ping\n", 5) == 5 ? 0 : 1);
    }
    close(p[1]);                            /* otherwise no EOF */
    char buf[64];
    ssize_t n;
    while ((n = read(p[0], buf, sizeof buf)) > 0)
        fwrite(buf, 1, (size_t)n, stdout);
    close(p[0]);
    return waitpid(pid, NULL, 0) < 0 || n < 0;
}
```

## Pitfalls

- Keeping an unused write end open, so the reader never sees end of file.
- Assuming one `write` arrives as one `read`. A stream has no message boundaries; frame the data.
- Parent writes to a child's stdin while the child fills the stdout pipe that nobody reads: both block.
- Leaving a FIFO or socket path behind, then failing with `EADDRINUSE` on restart (unlink a stale socket file before `bind`).

## Related

- [[file-descriptors]]
- [[shared-memory-and-mmap]]
- [[signals]]
- [[sockets-api]]
- [[packet-framing-strategies]]
- [[message-queues-and-pubsub]]
