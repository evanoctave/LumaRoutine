---
id: kb-sockets-api
title: "Sockets API"
type: note
domain: networking
tags: [networking, sockets, posix, c]
difficulty: 3
status: draft
prerequisites: [kb-tcp, kb-udp, kb-file-descriptors]
next: [kb-epoll-and-io-multiplexing]
verified: false
updated: 2026-12-23
aliases: [BSD sockets, getaddrinfo, bind listen accept]
sources: [tb-6-12-socket-programming]
---

# Sockets API

A socket is a file descriptor for a network endpoint. The POSIX sockets API (application programming interface) is the same shape on Linux, macOS and, largely, embedded stacks such as lwIP.

| Role | TCP | UDP |
|---|---|---|
| server | `socket`, `bind`, `listen`, `accept`, `recv`/`send`, `close` | `socket`, `bind`, `recvfrom`/`sendto`, `close` |
| client | `socket`, `connect`, `send`/`recv`, `close` | `socket`, `sendto`/`recvfrom` (or `connect` first) |

`accept` returns a new descriptor per connection; the listening one keeps listening. Use `getaddrinfo` for names and numbers, IPv4 and IPv6, and try each result:

```c
#define _POSIX_C_SOURCE 200809L
#include <netdb.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

int tcp_connect(const char *host, const char *port) /* fd or -1 */
{
    struct addrinfo hints = { .ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM };
    struct addrinfo *list, *ai;
    int fd = -1;

    if (getaddrinfo(host, port, &hints, &list) != 0)
        return -1;
    for (ai = list; ai != NULL; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0)
            continue;
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0)
            break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(list);
    return fd;
}
```

Byte order: convert ports and addresses placed in structures with `htons`/`htonl`, and back with `ntohs`/`ntohl`.

To serve many clients use `poll`, `epoll` (Linux), `kqueue` (macOS) or a thread per connection. Time limits: `SO_RCVTIMEO`, `SO_SNDTIMEO`, or non-blocking sockets with `poll`.

## Pitfalls

- Ignoring short counts. `send` and `recv` may transfer less than requested; loop.
- Not handling `EINTR`, or `EAGAIN` on non-blocking sockets.
- Forgetting `SO_REUSEADDR` on a server, or `htons` on the port.
- Dying from `SIGPIPE` when the peer disconnects.
- Checking `getaddrinfo` with `errno`; its error text comes from `gai_strerror`.

## Related

- [[tcp]]
- [[udp]]
- [[file-descriptors]]
- [[epoll-and-io-multiplexing]]
- [[errno-and-error-returns]]
- [[signals]]
- [[serialization-and-byte-order]]
- [[snippet-tcp-echo-client]]
- [[snippet-udp-send-receive]]
- [[strace-and-ltrace]]
