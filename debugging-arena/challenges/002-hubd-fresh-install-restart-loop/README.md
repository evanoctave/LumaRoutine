---
id: dbg-002-hubd-fresh-install-restart-loop-readme
title: "The daemon that never comes up on a fresh install"
type: challenge
domain: debugging
tags: [segfault, gdb, memory-map, configuration, daemon]
difficulty: 2
updated: 2026-12-23
---

# The daemon that never comes up on a fresh install

## Scenario

`hubd` is the sensor hub daemon that runs on the site computers: it collects readings from
the field buses and forwards them to a broker. Version 2.2 has been in service for about a
year on eleven sites without a single crash report.

Version 2.3 changed nothing in the C code. It changed the packaging: instead of the installer
generating a complete `hubd.conf` with every key written out, the package now ships the short
"quick start" file from the documentation and relies on the built-in defaults for the rest.

The ticket from the first site installed with the 2.3 package:

> hubd does not start on greenhouse-2. systemd restarts it every few seconds and it dies again
> immediately; the journal says the main process was killed by SEGV. Nothing useful in hubd's
> own log - it gets as far as "loading /etc/hubd/hubd.conf" and stops.
>
> Tried: reinstalled the package (same), ran the binary by hand as root (same), copied the
> binary from lab3 where it runs fine (same - so it is not a broken build). Copying lab3's
> hubd.conf over and editing the site name makes it start. Both files pass my eyeball check
> and the quick-start file is the shorter and simpler of the two.

The source tree you have contains the start-up part of the daemon: the configuration loader
(`src/config.c`), a small helper it uses (`src/endpoint.c`) and a `main` that performs the
same load the daemon does and prints the result. `conf/` holds both configuration files from
the ticket.

## What you observe

```console
$ make run-ok
build/hubd --check conf/site-lab3.conf
hubd: loading conf/site-lab3.conf
site         = lab3-east
topic_prefix = plant/lab3
upstream     = broker.example.com:8883
spool_dir    = /var/spool/hubd
interval_s   = 15
log_level    = info
hubd: configuration OK

$ make run
build/hubd --check conf/minimal.conf
hubd: loading conf/minimal.conf
make: *** [Makefile:42: run] Segmentation fault
```

`make test` fails: four of the eight cases are killed by a signal.

## Your task

1. Locate the faulting instruction with a debugger and answer three questions in writing
   before you change anything:
   - Which address does the program access when it dies, and is it reading or writing?
   - What is stored at that address? Can the debugger read it?
   - Which region of the process's memory does the address belong to, and what are that
     region's permissions?
2. Explain why the lab3 configuration never takes this path.
3. Fix the defect. `make test` must pass and `make run` must print the effective
   configuration for `conf/minimal.conf`.

## Rules

- You may edit the files under `src/`.
- Do not edit `tests/`, `include/`, the `Makefile` or the files in `conf/`. "Add the missing
  keys to minimal.conf" is the workaround the site already found, not the fix.
- The documented interfaces in `include/` are correct and stay as they are.

## How to run

```console
$ make            # build build/hubd
$ make run        # reproduce the crash
$ make run-ok     # the configuration that works
$ make test       # 0 only when the defect is fixed
$ make SAN=1 run  # the same run under AddressSanitizer + UBSan (build-san/)
$ gdb --args build/hubd --check conf/minimal.conf
```

Needs a C11 compiler and make; gdb (or lldb on macOS) for the investigation. Builds with gcc
and clang on Linux and macOS. On macOS the same defect is reported as a bus error (SIGBUS)
rather than a segmentation fault (not run on macOS by the author).

## What you will practise

- Telling a bad pointer from a good pointer used the wrong way.
- Reading a process memory map (`info proc mappings`, `/proc/<pid>/maps`) and the section
  table of an executable.
- Reading the READ/WRITE line of an AddressSanitizer SEGV report.
- Following a value back from the crash site to where it was produced.
