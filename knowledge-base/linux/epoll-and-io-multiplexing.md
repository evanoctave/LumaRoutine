---
id: kb-epoll-and-io-multiplexing
title: "epoll and I/O multiplexing"
type: note
domain: linux
tags: [linux, epoll, poll, event-loop, non-blocking]
difficulty: 4
status: draft
prerequisites: [kb-file-descriptors]
next: [kb-sockets-api]
verified: false
updated: 2026-12-23
aliases: [epoll, poll, select, event loop]
sources: [tb-6-12-socket-programming, tb-6-05-filesystems-and-io]
---

# epoll and I/O multiplexing

**I/O multiplexing** lets one thread wait on many file descriptors and handle whichever becomes ready, instead of blocking on one or dedicating a thread to each.

| API | Portability | Cost and limits |
|---|---|---|
| `select` | POSIX | scans all; only descriptors below `FD_SETSIZE` (1024 with glibc) |
| `poll` | POSIX | scans the whole array on every call; no fixed limit |
| `epoll` | Linux only | interest set kept in the kernel; returns only ready entries |
| `kqueue` | BSD, macOS | the equivalent facility there |

For a few descriptors use `poll`. For many mostly idle connections use `epoll`: `epoll_create1`, `epoll_ctl` (add, modify, delete), `epoll_wait`.

Linux-only example:

```c
#include <stdio.h>
#include <sys/epoll.h>
#include <unistd.h>

int main(void)
{
    int p[2];
    if (pipe(p) < 0) { perror("pipe"); return 1; }
    int ep = epoll_create1(EPOLL_CLOEXEC);
    if (ep < 0) { perror("epoll_create1"); return 1; }
    struct epoll_event ev = { .events = EPOLLIN, .data.fd = p[0] };
    if (epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &ev) < 0) { perror("epoll_ctl"); return 1; }
    if (write(p[1], "x", 1) != 1) { perror("write"); return 1; }

    struct epoll_event out[8];
    int n = epoll_wait(ep, out, 8, 1000);       /* timeout in ms */
    if (n < 0) { perror("epoll_wait"); return 1; }
    for (int i = 0; i < n; i++)
        printf("fd %d readable\n", out[i].data.fd);
    close(ep); close(p[0]); close(p[1]);
    return 0;
}
```

| Trigger mode | Reports | Rule |
|---|---|---|
| Level (default) | while the descriptor **is** ready | simple; unread data is reported again |
| Edge (`EPOLLET`) | when **new** activity arrives | non-blocking descriptor; read or write until `EAGAIN` |

## Pitfalls

- Edge-triggered mode without draining: the connection stalls.
- Leaving `EPOLLOUT` enabled with nothing to send; a writable socket wakes the loop continuously.
- Blocking inside a handler (slow disk, name lookup), which freezes every connection.
- Adding a regular file: `epoll_ctl` fails with `EPERM`.
- Assuming `close` removes a registration while a duplicated descriptor still refers to the same open file description.
- Treating `EINTR` from `epoll_wait` as fatal.
- Ignoring `EPOLLHUP` and `EPOLLERR`, which are reported even if not requested.

## Related

- [[file-descriptors]]
- [[sockets-api]]
- [[event-driven-firmware]]
- [[event-queues]]
- [[backpressure]]
- [[signals]]
