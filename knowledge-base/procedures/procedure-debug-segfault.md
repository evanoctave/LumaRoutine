---
id: kb-procedure-debug-segfault
title: "Procedure: debug a segmentation fault"
type: procedure
domain: debugging
tags: [procedure, segfault, gdb, memory]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [SIGSEGV triage]
sources: [tb-3-09-debugging-tools-and-methodology, tb-1-03-memory-model-stack-heap-static]
---

# Procedure: debug a segmentation fault

## When to use
A host program dies with `Segmentation fault` (signal SIGSEGV): the process touched an address it may not use in that way. On a microcontroller use [[procedure-debug-hardfault]].

## What you need
A `-g` build, GDB (LLDB on macOS), sanitizers, the input that triggered it.

## Decision path
```mermaid
flowchart TD
  A["SIGSEGV"] --> B{"Reproducible?"}
  B -->|no| C["Enable core dumps and wait"]
  B -->|yes| D["Run under ASan and UBSan"]
  D --> E{"Report before crash?"}
  E -->|yes| F["Fix first report"]
  E -->|no| G["GDB backtrace and address"]
  C --> G
  G --> F
```

## Steps
1. **Save** the command, input and binary. Check `dmesg | tail` on Linux for the faulting address if you have nothing else.
2. **Rebuild with sanitizers:**

```sh
gcc -std=c11 -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined app.c -o app
./app
```

Healthy after the fix: no report. The report names the error kind, the bad access stack, and where the memory was allocated and freed ([[address-sanitizer-output]]). It often catches the corruption before the crash site.
3. **Backtrace** if there is no report: `gdb --args ./app args`, `run`, `bt`, `frame N`, `info locals`, `p ptr`. Healthy: frames with your file names; `??` frames mean a smashed stack or missing symbols.
4. **Core dump** for a crash you cannot rerun: `ulimit -c unlimited`, run, then `gdb ./app core`; on systemd systems `coredumpctl gdb` ([[core-dumps]]).
5. **Classify the address** (`p $_siginfo._sifields._sigfault.si_addr` on Linux):

| Address | Likely cause |
|---|---|
| 0 or small | null pointer or member of a null struct |
| just beyond the stack | deep or infinite recursion, [[procedure-debug-stack-overflow]] |
| plausible heap | use after free, overflow into metadata |
| in code or a string literal | write to read-only memory |
| garbage pattern | uninitialised pointer |

6. **Walk backwards** to where the bad pointer was made. If it was valid earlier, set `watch -l ptr` and rerun ([[gdb-watchpoints-and-breakpoints]]).
7. **Fix the cause**, add the input as a test, rerun under sanitizers.

## Common dead ends
- Adding a null check at the crash line when the pointer is stale, not null.
- Debugging an optimised build where variables are optimised out.
- A crash inside `malloc` or `free`: the heap was corrupted earlier by someone else.

## Pitfalls
- Trusting a binary that no longer matches the source.
- Returning the address of a local variable.
- `printf` buffering: the last line you see is not the last line executed.

## Related
[[reading-a-stack-trace]], [[memory-corruption-symptoms]], [[undefined-behavior]], [[sheet-gdb-commands]], [[gdb-essentials]], [[sanitizers]]
