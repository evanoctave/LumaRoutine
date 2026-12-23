---
id: kb-printf-debugging-and-logging
title: "printf debugging and logging"
type: note
domain: debugging
tags: [debugging, logging, printf, tracing]
difficulty: 2
status: draft
prerequisites: [kb-debugging-method]
next: [kb-heisenbugs]
verified: false
updated: 2026-12-23
aliases: [tracing, log levels]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# printf debugging and logging

printf debugging is adding output statements to learn what a program did. Logging is the permanent, structured version: messages with a severity level, a timestamp and a source, which can be filtered without editing code. It suits failures that unfold over time, where halting in a debugger would destroy the timing.

## A minimal level-filtered log macro

```c
#include <stdio.h>

#ifndef LOG_LEVEL
#define LOG_LEVEL 2            /* 0 off, 1 error, 2 info, 3 debug */
#endif

#define LOG(level, ...)                                          \
    do {                                                         \
        if ((level) <= LOG_LEVEL) {                              \
            fprintf(stderr, "[%d] %s:%d ", (level),              \
                    __func__, __LINE__);                         \
            fprintf(stderr, __VA_ARGS__);                        \
            fputc('\n', stderr);                                 \
        }                                                        \
    } while (0)

int main(void)
{
    LOG(2, "boot, version %s", "0.1");
    LOG(3, "not printed at level 2");
    return 0;
}
```

## Cost on a microcontroller

A UART (Universal Asynchronous Receiver-Transmitter) at 115200 baud with 8N1 framing sends 10 bits per byte, so 11520 bytes per second. A blocking 40-byte message takes about 3.5 ms: far too long inside an interrupt handler. See [[uart]].

| Channel | Intrusiveness | Notes |
|---|---|---|
| Blocking UART | High | Simple, works early in bring-up |
| Buffered UART with interrupt or DMA | Medium | Needs a [[ring-buffer]] and a drop counter |
| SWO / ITM | Low | Needs probe and pin ([[swd-and-jtag]]) |
| [[semihosting]] | Very high on hardware | Halts the core per call; hangs or faults with no debugger attached |
| Binary events in a RAM ring | Very low | Decode later on the host |
| GPIO toggle | Lowest | One bit, precise timing on an analyzer |

## Pitfalls

- `stdout` is buffered: the last lines before a crash vanish. Use `stderr` or `fflush`.
- Calling `printf` from an interrupt or signal handler: not safe ([[reentrancy]], [[signals]]).
- Side effects inside log arguments that disappear when the level is filtered.
- Passing external data as the format string (`printf(msg)`): a vulnerability. Use `printf("%s", msg)` ([[sheet-printf-format-specifiers]]).
- Logging secrets.
- Messages without context. Log the value and what was expected, not "here 2".

## Related

- [[heisenbugs]]
- [[semihosting]]
- [[newlib-and-syscalls]]
- [[procedure-debug-uart-no-output]]
- [[snippet-hex-dump]]
