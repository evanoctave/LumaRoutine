---
id: kb-gdb-watchpoints-and-breakpoints
title: "GDB watchpoints and breakpoints"
type: note
domain: debugging
tags: [debugging, gdb, breakpoints, watchpoints]
difficulty: 2
status: draft
prerequisites: [kb-gdb-essentials]
next: [kb-remote-debugging-with-gdb]
verified: false
updated: 2026-12-23
aliases: [watchpoint, breakpoint]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# GDB watchpoints and breakpoints

A **breakpoint** stops the program when execution reaches a location. A **watchpoint** stops it when data changes (or is accessed), whichever instruction does it. Use a watchpoint for "who is overwriting this variable?". GDB (the GNU Debugger) implements both.

| Command | Effect |
|---|---|
| `break file.c:42`, `break func` | Stop at a location |
| `tbreak func` | Stop once, then delete |
| `break f if i == 100` | Conditional stop |
| `ignore 2 99` | Skip the next 99 hits of breakpoint 2 |
| `watch s.limit` | Stop when the value changes |
| `rwatch x`, `awatch x` | Stop on read, on read or write |
| `watch *(uint32_t *)0x20000100` | Watch a raw address |
| `commands 2` ... `end` | Run commands on each hit (end with `continue` to trace) |
| `hbreak func` | Force a hardware breakpoint |
| `info breakpoints`, `delete N` | List, remove |

## Worked example

```c
#include <stdio.h>

static struct { int buf[4]; int limit; } s = { .limit = 10 };

int main(void)
{
    for (int i = 0; i <= 4; i++)      /* bug: <= */
        ((int *)&s)[i] = i;
    printf("%d\n", s.limit);
    return 0;
}
```

(The cast keeps the demonstration inside one object.) Run `break main`, `run`, `watch s.limit`, `continue`: GDB stops and prints `Old value = 10`, `New value = 4`, at the writing line.

## Hardware limits

A software breakpoint patches an instruction in RAM. Code in flash needs hardware comparators, which are few: the Cortex-M4 in the STM32F446 has six instruction breakpoints (Flash Patch and Breakpoint unit) and four watchpoint comparators (Data Watchpoint and Trace unit). Other cores differ; check the core's Technical Reference Manual.

## Pitfalls

- Watching a local after its frame returns: GDB deletes the watchpoint. Watch the address instead (`watch -l expr`).
- A watchpoint GDB cannot put in hardware becomes a software one that single-steps the program, extremely slowly.
- Writes by DMA (Direct Memory Access) do not trigger processor watchpoints. See [[dma]].
- Breakpoints halt the core, not the outside world: motors keep spinning, buses time out, watchdogs may reset. See [[watchdog-timers]].
- Optimized code reorders lines; debug logic at `-Og`, then confirm at the release level.

## Related

- [[gdb-essentials]]
- [[sheet-gdb-commands]]
- [[memory-corruption-symptoms]]
- [[remote-debugging-with-gdb]]
- [[swd-and-jtag]]
