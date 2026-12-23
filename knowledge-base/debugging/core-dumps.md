---
id: kb-core-dumps
title: "Core dumps"
type: note
domain: debugging
tags: [debugging, gdb, linux, post-mortem]
difficulty: 2
status: draft
prerequisites: [kb-reading-a-stack-trace]
next: [kb-post-mortem-writing]
verified: false
updated: 2026-12-23
aliases: [core file]
sources: [tb-3-09-debugging-tools-and-methodology, tb-6-01-linux-fundamentals-and-internals]
---

# Core dumps

A core dump is a file holding a process's memory and register values at the moment it was killed, typically by `SIGSEGV`, `SIGABRT` (failed `assert`) or `SIGFPE`. Opened in a debugger with the matching executable, it lets you inspect the crash after the fact, without reproducing it.

## Get one on Linux

```bash
ulimit -c unlimited                  # this shell and its children
cat /proc/sys/kernel/core_pattern    # where the kernel sends it
./app                                # "Segmentation fault (core dumped)"
gdb ./app core                       # file name depends on core_pattern
```

If `core_pattern` starts with `|`, the dump is piped to a handler. With systemd-coredump use `coredumpctl list` and `coredumpctl gdb`. For a service, set `LimitCORE=infinity` in the unit ([[systemd-units]]). On macOS, cores go to `/cores` when `ulimit -c` allows it; open with `lldb -c`.

To snapshot a live process without killing it: `gcore <pid>`.

## First commands

| Command | Shows |
|---|---|
| `bt` / `thread apply all bt` | Call stacks |
| `frame N`, `info locals`, `p *ptr` | State in one frame |
| `info registers`, `x/8i $pc` | The faulting instruction |
| `info sharedlibrary` | Whether library symbols were found |

## Test program

```c
#include <stddef.h>

struct node { int value; struct node *next; };

static int sum_two(const struct node *n)
{
    int s = 0;
    for (int i = 0; i < 2; i++) { s += n->value; n = n->next; }
    return s;
}

int main(void)
{
    struct node a = { 1, NULL };
    return sum_two(&a);           /* second iteration dereferences NULL */
}
```

Built with `-g -O0`, the core shows frame `#0 sum_two (n=0x0)` called from `main`.

## Pitfalls

- Opening a core with a different build of the executable. The trace looks plausible and is wrong.
- Core size limit of 0 (a common default), then assuming no dump is possible.
- Privileged (set-user-ID) processes are not dumped by default.
- A core contains everything that was in memory, including keys and passwords. Do not share it casually.
- Microcontrollers have no operating system to write a core. The equivalent is saving the fault registers and stacked frame to retained RAM or flash in the fault handler ([[hardfault-debugging]]).

## Related

- [[reading-a-stack-trace]]
- [[gdb-essentials]]
- [[signals]]
- [[post-mortem-writing]]
- [[procedure-debug-segfault]]
