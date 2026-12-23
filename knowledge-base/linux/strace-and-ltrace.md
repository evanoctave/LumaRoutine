---
id: kb-strace-and-ltrace
title: "strace and ltrace"
type: note
domain: linux
tags: [linux, debugging, tracing, strace]
difficulty: 2
status: draft
prerequisites: [kb-system-calls]
next: [kb-debugging-method]
verified: false
updated: 2026-12-23
aliases: [system call tracing]
sources: [tb-6-06-system-calls, tb-3-09-debugging-tools-and-methodology]
---

# strace and ltrace

`strace` shows every **system call** a process makes, with arguments, return value and error, and the signals it receives. `ltrace` shows calls into **shared libraries**. Use them when a program misbehaves at its boundary with the system and you have no logs or source: missing files, permission errors, hangs, unexpected network traffic.

```bash
strace -f -o trace.txt ./app          # follow threads and children, save output
strace -e trace=openat,execve ./app   # only these calls
strace -e trace=%network ./app        # a class: %file %process %network %signal
strace -f -tt -T ./app                # timestamps and time spent in each call
strace -y -e trace=read,write ./app   # show paths behind descriptors
strace -c ./app                       # summary: counts, time, errors
sudo strace -f -p 1234                # attach to a running process
ltrace -e malloc+free ./app           # selected library calls
```

Reading a line:

```text
openat(AT_FDCWD, "/etc/app.conf", O_RDONLY) = -1 ENOENT (No such file or directory)
```

| Symptom | What to look for |
|---|---|
| "File not found" with no name | `openat` or `execve` returning `ENOENT` |
| Permission problem | `EACCES` or `EPERM` and the path |
| Hang | last unfinished call: `read`, `futex` (lock or condition wait), `connect`, `poll` |
| Slow | `-T` and `-c`; thousands of one-byte reads or writes |
| Network failure | `connect` returning `ECONNREFUSED` or `ETIMEDOUT` |

Attaching to another process may be refused by the Yama setting `kernel.yama.ptrace_scope` (common on Ubuntu) or missing privilege; inside containers, tracing can also be restricted.

macOS has no `strace`; its DTrace-based tools are restricted by System Integrity Protection, so trace inside the Linux VM.

## Pitfalls

- Omitting `-f` and missing everything done by threads or child processes.
- Treating every `-1` as the bug: programs routinely probe for optional files. Look at the last failure before the error.
- Using it for timing measurements: tracing slows the target heavily and can hide races.
- Saving traces that contain passwords or tokens passed in `read`, `write` or `execve` arguments.
- Expecting `ltrace` to work on every binary: statically linked and some hardened builds show little or nothing.

## Related

- [[system-calls]]
- [[debugging-method]]
- [[file-descriptors]]
- [[gdb-essentials]]
- [[heisenbugs]]
- [[network-troubleshooting-tools]]
