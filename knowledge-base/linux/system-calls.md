---
id: kb-system-calls
title: "System calls"
type: note
domain: linux
tags: [linux, syscall, kernel, errno]
difficulty: 2
status: draft
prerequisites: []
next: [kb-strace-and-ltrace, kb-file-descriptors]
verified: false
updated: 2026-12-23
aliases: [syscall, syscalls]
sources: [tb-6-06-system-calls]
---

# System calls

A **system call** is the controlled entry from user code into the kernel, used for anything a process may not do by itself: input/output, creating processes, mapping memory, talking to hardware. You normally call a C library (libc) wrapper; the wrapper loads a call number and arguments into registers and executes a trap instruction that raises the privilege level.

| Architecture (Linux ABI) | Instruction | Number in | Arguments in |
|---|---|---|---|
| x86-64 | `syscall` | `rax` | `rdi rsi rdx r10 r8 r9` |
| AArch64 | `svc #0` | `x8` | `x0`-`x5` |
| 32-bit Arm (EABI) | `svc #0` | `r7` | `r0`-`r6` |

(Source: the `syscall(2)` manual page.) The kernel returns a negative error number on failure; the libc wrapper turns it into a return value of `-1` and sets `errno`.

A system call costs far more than a function call because of the privilege transition and the kernel's checks, so batch small reads and writes. A few calls such as `clock_gettime` are usually served by the **vDSO** (virtual dynamic shared object, kernel code mapped into the process) without entering the kernel, so a tracer does not show them.

`read` and `write` may transfer fewer bytes than asked, and a blocking call may fail with `EINTR` when a signal handler runs. A robust write loops:

```c
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>
#include <unistd.h>

/* Returns 0 once all len bytes are written, -1 with errno set otherwise. */
static int write_all(int fd, const void *buf, size_t len)
{
    const char *p = buf;
    while (len > 0) {
        ssize_t n = write(fd, p, len);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        p += n;
        len -= (size_t)n;
    }
    return 0;
}

int main(void)
{
    const char *msg = "ok\n";
    return write_all(STDOUT_FILENO, msg, strlen(msg)) == 0 ? 0 : 1;
}
```

Manual section 2 documents system calls (`man 2 write`); section 3 documents library functions.

## Pitfalls

- Ignoring return values, so a full disk or closed peer goes unnoticed.
- Reading `errno` after a call that succeeded: its value is only meaningful after a failure.
- Calling `printf` between the failure and the `errno` check, which may overwrite it.
- Looping on `read` without handling `0`, which means end of file.
- On a non-blocking descriptor, treating `EAGAIN` as fatal or spinning on it instead of waiting for readiness.

## Related

- [[file-descriptors]]
- [[strace-and-ltrace]]
- [[kernel-vs-user-space]]
- [[errno-and-error-returns]]
- [[privilege-levels]]
- [[newlib-and-syscalls]]
