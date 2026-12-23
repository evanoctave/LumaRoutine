---
id: kb-signals
title: "Signals"
type: note
domain: linux
tags: [linux, signals, async-signal-safety]
difficulty: 3
status: draft
prerequisites: [kb-processes-and-threads]
next: [kb-pipes-and-ipc]
verified: false
updated: 2026-12-23
aliases: [SIGTERM, SIGKILL, signal handler]
sources: [tb-6-02-processes-and-threads]
---

# Signals

A **signal** is an asynchronous notification delivered to a process or thread. Each signal has a **disposition**: default action, ignore, or run a handler. A **blocked** signal stays pending until unblocked. Standard signals are not queued, so several arrivals while one is pending are merged.

| Signal | Number (x86, Arm) | Default | Typical cause |
|---|---|---|---|
| `SIGHUP` | 1 | terminate | terminal hang-up; daemons often reload |
| `SIGINT` | 2 | terminate | Ctrl-C |
| `SIGABRT` | 6 | core | `abort`, failed `assert` |
| `SIGBUS` | 7 | core | e.g. access past end of a mapped file |
| `SIGKILL` | 9 | terminate | cannot be caught, blocked or ignored |
| `SIGSEGV` | 11 | core | invalid memory access |
| `SIGPIPE` | 13 | terminate | write to a pipe or socket with no reader |
| `SIGTERM` | 15 | terminate | polite stop request (`kill` default) |
| `SIGCHLD` | 17 | ignore | child stopped or terminated |
| `SIGSTOP` | 19 | stop | cannot be caught, blocked or ignored |

Numbers differ on some architectures and on macOS, so use the names (`signal(7)`). A shell reports death by signal N as exit status 128+N.

Install handlers with `sigaction`, and only set a flag inside them:

```c
#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>

static volatile sig_atomic_t stop;

static void on_term(int sig) { (void)sig; stop = 1; }

int main(void)
{
    struct sigaction sa = { .sa_handler = on_term };
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGTERM, &sa, NULL) < 0) { perror("sigaction"); return 1; }
    raise(SIGTERM);                 /* demonstration only */
    printf("stop=%d\n", (int)stop);
    return 0;
}
```

A handler may call only **async-signal-safe** functions (list in `signal-safety(7)`): `write` and `_exit` are, `printf` and `malloc` are not. Without the `SA_RESTART` flag, interrupted blocking calls fail with `EINTR`; some calls fail that way even with it.

In threaded programs the cleanest design blocks the signals in every thread (set the mask before creating threads) and lets one thread receive them with `sigwait`. Linux also offers `signalfd` for event loops.

## Pitfalls

- Testing the flag, then calling a blocking function: a signal arriving between the two is missed. Use `ppoll`, `signalfd` or a self-pipe.
- Not preserving `errno` in a handler that calls functions which set it.
- A network server dying silently on `SIGPIPE`; ignore it and handle the `EPIPE` error.
- Using `kill -9` first, which skips all cleanup.

## Related

- [[processes-and-threads]]
- [[posix-threads]]
- [[volatile-keyword]]
- [[reentrancy]]
- [[core-dumps]]
- [[systemd-units]]
- [[snippet-posix-signal-handler]]
