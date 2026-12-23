---
id: kb-reading-a-stack-trace
title: "Reading a stack trace"
type: note
domain: debugging
tags: [debugging, backtrace, symbols]
difficulty: 2
status: draft
prerequisites: [kb-debugging-method]
next: [kb-core-dumps]
verified: false
updated: 2026-12-23
aliases: [backtrace, call stack]
sources: [tb-3-09-debugging-tools-and-methodology]
---

# Reading a stack trace

A stack trace (backtrace) is the chain of active function calls at one instant. Frame `#0` is where execution stopped; each higher number is the caller, and its line is the call it has not yet returned from. It tells you **where** the failure was noticed and **how** execution got there, not necessarily where the bad value was created.

## Example

AddressSanitizer report from a one-past-the-end write (addresses shortened):

```text
WRITE of size 4 at 0x502000000020 thread T0
    #0 0x5618... in main a.c:5
    #1 0x7f7a... in __libc_start_call_main ...
```

Reading order:

1. The error line: what kind of access, what size.
2. The topmost frame **in your code**. Library frames above it (`memcpy`, `free`, `abort`) are usually victims of your arguments.
3. The arguments in that frame. A pointer of `0x0` or a tiny value such as `0x8` suggests a null pointer plus a member offset.
4. Walk up until the bad value is first wrong.
5. For heap errors, also read the "allocated by" and "freed by" traces.

## From address to source line

```bash
arm-none-eabi-addr2line -f -C -e firmware.elf 0x08000022   # function, then file:line
addr2line -f -C -e ./app 0x1184    # position-independent executable: use the file offset
```

The ELF (Executable and Linkable Format) file must be the exact build that ran. Keep it with every release, together with its map file ([[map-files]]).

| What you see | Meaning |
|---|---|
| `??` or no names | Stripped binary, or wrong symbol file. Build with `-g` |
| Line slightly off, frames missing | Optimization inlined or tail-called functions |
| Garbage after a few frames | Corrupted stack, or code without unwind information |
| The same function thousands of times | Unbounded recursion, stack overflow |

In GDB: `bt`, `bt full` (with locals), `frame 2`, `info args`, `thread apply all bt`.

## Pitfalls

- Fixing the line in frame `#0` (adding a null check) without asking why the pointer was null.
- Symbolizing with a rebuilt ELF. Addresses move with any change.
- A return address points **after** the call instruction, so a naive address lookup can name the following line.
- On Cortex-M, a saved return address has bit 0 set (Thumb state); a link register value starting `0xFFFFFF` in a handler is an EXC_RETURN code, not a code address. See [[cortex-m-stack-frames]].

## Related

- [[gdb-essentials]]
- [[core-dumps]]
- [[address-sanitizer-output]]
- [[hardfault-debugging]]
- [[binutils-tools]]
- [[aapcs-calling-convention]]
