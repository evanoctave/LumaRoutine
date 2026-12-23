---
id: kb-newlib-and-syscalls
title: "Newlib and system calls"
type: note
domain: toolchain
tags: [toolchain, newlib, libc, cortex-m]
difficulty: 3
status: draft
prerequisites: [kb-startup-code]
next: [kb-semihosting]
verified: false
updated: 2026-12-23
aliases: ["newlib-nano", "syscall stubs", "retargeting printf"]
sources: [tb-4-02-bare-metal-programming-and-startup]
---

# Newlib and system calls

Newlib is the C library shipped with most bare-metal Arm toolchains. It has no operating system underneath, so functions that need one call a few **stubs** that you provide. Retargeting means writing them for your board.

| Stub | Needed by | Minimal behaviour |
|---|---|---|
| `_write` | `printf`, `puts` | send bytes to a serial port |
| `_read` | `scanf`, `getchar` | receive bytes |
| `_sbrk` | `malloc` (and often `printf`) | grow the heap, fail at a limit |
| `_close`, `_fstat`, `_isatty`, `_lseek` | stdio | fixed answers |
| `_exit`, `_kill`, `_getpid` | `exit`, `abort` | halt or reset |

```c
#include <errno.h>
#include <stddef.h>

extern char end;              /* linker script: first free RAM address */
extern char _heap_limit;      /* linker script: you define this        */

void *_sbrk(ptrdiff_t incr)
{
    static char *brk = &end;
    if (incr > &_heap_limit - brk || incr < &end - brk) {
        errno = ENOMEM;
        return (void *)-1;
    }
    char *prev = brk;
    brk += incr;
    return prev;
}
```

Link options: `--specs=nano.specs` selects the smaller newlib-nano; add `-u _printf_float` if `printf` must format floating point with it. `--specs=nosys.specs` supplies failing stubs so the program links.

## Pitfalls

- `printf` output never appears: `stdout` is buffered. End with `\n`, call `fflush(stdout)`, or `setvbuf(stdout, NULL, _IONBF, 0)`.
- An `_sbrk` with no limit lets the heap run into the stack silently.
- `%f` prints nothing with newlib-nano unless `_printf_float` is linked.
- `printf` and `malloc` from an interrupt handler or several tasks is unsafe without configured locks and reentrancy support.
- "`_write` is not implemented and will always fail" at link time is a warning that you are still using a stub.

## Related

- [[startup-code]]
- [[linker-scripts]]
- [[semihosting]]
- [[reentrancy]]
- [[memory-management-in-rtos]]
- [[uart]]
