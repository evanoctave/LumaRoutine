---
id: kb-gdb-essentials
title: "GDB essentials"
type: note
domain: toolchain
tags: [toolchain, gdb, debugging]
difficulty: 2
status: draft
prerequisites: [kb-compilation-pipeline]
next: [kb-remote-debugging-with-gdb]
verified: false
updated: 2026-12-23
aliases: ["GNU debugger", "gdb commands"]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# GDB essentials

GDB, the GNU debugger, stops a program and lets you examine its stack, variables, memory and registers. Build with `-g` and preferably `-Og` or `-O0`.

```sh
gdb --args ./app input.txt      # host program with arguments
gdb ./app core                  # post-mortem from a core dump
gdb-multiarch app.elf           # Arm firmware, then: target extended-remote :3333
```

| Command | Action |
|---|---|
| `run`, `continue` (`c`) | start, resume |
| `break file.c:42`, `break func` | breakpoint |
| `tbreak`, `delete`, `info breakpoints` | one-shot, remove, list |
| `watch var` | stop when the value changes |
| `next` / `step` / `finish` | over, into, out |
| `stepi`, `x/8i $pc` | one instruction, show next eight |
| `backtrace` (`bt`), `frame 2` | call stack, select frame |
| `print x`, `print/x x`, `ptype x` | value, hex, type |
| `print arr[0]@8` | eight elements |
| `x/16xw 0x20000000` | 16 words in hex |
| `info registers`, `info locals` | state of the frame |
| `set var x = 3` | change a value |
| `thread apply all bt` | every thread |
| `break f if n > 10` | conditional breakpoint |
| `layout src` | text user interface |

Port 3333 is OpenOCD's default GDB port; QEMU's `-s` option listens on 1234 and `-S` halts at reset. With a remote target use `load`, `monitor reset halt` (a server command, OpenOCD syntax) and `continue` instead of `run`.

## Pitfalls

- Debugging an ELF that differs from what is flashed. Check with `compare-sections`.
- Halting a microcontroller does not stop peripherals or external devices: motors keep running and communication times out.
- A core has a limited number of hardware breakpoints and watchpoints; breakpoints in flash consume them.
- Reading a peripheral register from the debugger can have side effects, such as clearing a status flag.
- `<optimized out>` is the optimiser, not a GDB bug.

## Related

- [[sheet-gdb-commands]]
- [[gdb-watchpoints-and-breakpoints]]
- [[remote-debugging-with-gdb]]
- [[core-dumps]]
- [[swd-and-jtag]]
- [[procedure-debug-segfault]]
