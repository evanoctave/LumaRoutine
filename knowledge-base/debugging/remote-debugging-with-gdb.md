---
id: kb-remote-debugging-with-gdb
title: "Remote debugging with GDB"
type: note
domain: debugging
tags: [debugging, gdb, gdbserver, qemu, openocd]
difficulty: 2
status: draft
prerequisites: [kb-gdb-essentials, kb-cross-compilation]
next: [kb-openocd-and-debug-probes]
verified: false
updated: 2026-12-23
aliases: [remote target, gdbserver]
sources: [tb-3-09-debugging-tools-and-methodology, tb-4-19-stm32-development, tb-6-09-embedded-linux-and-cross-compilation]
---

# Remote debugging with GDB

In remote debugging, GDB (the GNU Debugger) runs on your computer with the symbols, while a small **stub** next to the target controls execution. They speak the GDB Remote Serial Protocol over TCP or a serial line. The stub can be `gdbserver`, QEMU, or a probe server such as OpenOCD.

```text
 host: gdb + firmware.elf  <--TCP-->  stub  <--SWD / ptrace / emulation-->  target
```

## Recipes

| Target | Start the stub | Connect in GDB |
|---|---|---|
| Linux board | `gdbserver :2345 ./app` | `target remote board.example.com:2345` |
| Running process | `gdbserver --attach :2345 PID` | same |
| QEMU | add `-S -gdb tcp::1234` (`-s` is short for port 1234) | `target remote :1234` |
| Board via OpenOCD | `openocd -f board/st_nucleo_f4.cfg` | `target extended-remote :3333` |

`-S` makes QEMU wait at reset until GDB says `continue`.

For cross targets use `arm-none-eabi-gdb` or `gdb-multiarch`, and give it the unstripped ELF. For Linux targets, `set sysroot /path/to/target/rootfs` so library symbols match.

## Typical microcontroller session

```text
(gdb) target extended-remote :3333
(gdb) monitor reset halt
(gdb) load                 # program the ELF into the target
(gdb) compare-sections     # confirm target memory matches the ELF
(gdb) break main
(gdb) continue
```

`monitor` passes a command to the stub, so its vocabulary depends on whether that is OpenOCD, QEMU or something else.

## Pitfalls

- Host ELF and target binary differ: breakpoints land in odd places. Run `compare-sections`, or rebuild and redeploy.
- `gdbserver` and probe servers have no authentication: anyone who can connect controls the target. Keep them on loopback and forward with `ssh -L 2345:localhost:2345 user@host` ([[ssh-essentials]]).
- Using `run` with `target remote`: the program already exists, use `continue`.
- A target in deep sleep or with its debug pins reconfigured refuses to attach; connect under reset ([[openocd-and-debug-probes]]).
- Stripping the host copy too. Strip only what you deploy.

## Related

- [[openocd-and-debug-probes]]
- [[swd-and-jtag]]
- [[gdb-essentials]]
- [[cross-compilation]]
- [[semihosting]]
