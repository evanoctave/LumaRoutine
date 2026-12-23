---
id: dbg-004-bootloader-agent-line-two-readme
title: "The loader that dies on the rework bench"
type: challenge
domain: debugging
tags: [segfault, gdb, core-dump, function-pointers, bootloader, protocol]
difficulty: 4
updated: 2026-12-23
---

# The loader that dies on the rework bench

## Scenario

A product's field-update loader takes framed commands over a serial line. For debugging, the
same command processor (`src/proto.c`, `src/loader.c`) builds on the PC as `fwagent`, which
replays a recorded session. The protocol and the loader's promises are in `include/`.

Hand-over note, Wednesday 16 December:

> A unit that station 1 programmed without any trouble yesterday was moved to the rework bench.
> Flashing it there kills the loader: the unit stops answering and needs a power cycle. On the
> PC build the same serial log ends in "Segmentation fault". Station 1 has flashed some
> hundreds of units with no failure. The bench PC is older and nobody has updated its tools. I
> suspected a bad serial adapter, but the frame checksums in the log are all good. I took a
> core dump and gdb shows a function called `??`, which did not help me.

## What you observe

```console
$ make run-ok
...
7 commands, 1 pages written, 0 errors

$ make run
build/fwagent data/rework-2026-12-16.hex
# station 1, flashing tool 2.3
  1  cmd 0x10  len   0  -> status 0 02 03 10
  ...
  6  cmd 0x14  len   1  -> status 0 F1 58
# same unit moved to the rework bench, flashing tool 1.8
make: *** [Makefile:41: run] Segmentation fault
```

`make test` fails with two crashed cases. The build uses release optimisation (`-O2 -g`), as
the shipped loader does.

## Your task

1. Work from a core dump, as you would with a unit in the field. Explain the value of the
   program counter at the crash: where did that exact number come from?
2. Explain how execution got there, then fix the defect so the loader keeps the promise in
   `include/loader.h`.
3. `make test` must pass and `make run` must finish the session.

## Rules

- You may edit the files under `src/`.
- Do not edit `tests/`, `include/`, the `Makefile` or the session files.

## How to run

```console
$ make
$ make run                 # reproduce
$ ulimit -c unlimited      # allow core files in this shell
$ build/fwagent data/rework-2026-12-16.hex
$ gdb build/fwagent core   # the file may be named core.PID
$ make test
```

Where the core file goes is set by `/proc/sys/kernel/core_pattern`; on distributions using
systemd use `coredumpctl gdb fwagent`. On macOS, run under `lldb` instead. You can also simply
run the program under the debugger.

## What you will practise

- Loading a core dump and reading a backtrace that begins outside any function.
- Recovering values that the optimiser removed, from the caller's frame and from memory.
- Tracing a bad address back to the bytes it was made of.
- Knowing what a sanitizer does not check.
