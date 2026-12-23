---
id: kb-semihosting
title: "Semihosting"
type: note
domain: toolchain
tags: [toolchain, debugging, arm, qemu]
difficulty: 3
status: draft
prerequisites: [kb-startup-code]
next: [kb-printf-debugging-and-logging]
verified: false
updated: 2026-12-23
aliases: ["Arm semihosting"]
sources: [tb-4-02-bare-metal-programming-and-startup, tb-3-09-debugging-tools-and-methodology]
---

# Semihosting

Semihosting lets target code ask the attached debugger or emulator to do input and output on the host: print text, read files, end the run with a status. No UART (serial port hardware) or driver is needed, which makes it ideal under QEMU.

On Arm M-profile cores the request is the instruction `BKPT 0xAB`, with the operation number in `r0` and the parameter in `r1`.

| Operation | `r0` | `r1` |
|---|---|---|
| `SYS_WRITEC` | `0x03` | pointer to one character |
| `SYS_WRITE0` | `0x04` | pointer to a NUL-terminated string |
| `SYS_EXIT` | `0x18` | reason; `0x20026` means normal application exit |

```c
static int semihost(int op, const void *arg)
{
#if defined(__arm__)
    register int r0 __asm__("r0") = op;
    register const void *r1 __asm__("r1") = arg;
    __asm__ volatile ("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
    return r0;
#else
    (void)op; (void)arg;
    return -1;              /* not an Arm target */
#endif
}

void sh_puts(const char *s) { (void)semihost(0x04, s); }
void sh_exit(void)          { (void)semihost(0x18, (const void *)0x20026); }
```

Enable it on the host side:

```sh
qemu-system-arm -M netduinoplus2 -nographic -semihosting-config enable=on,target=native \
    -kernel app.elf
# OpenOCD, from GDB:   monitor arm semihosting enable
# with newlib:         --specs=rdimon.specs  (call initialise_monitor_handles())
```

## Pitfalls

- With no debugger attached, `BKPT` escalates to HardFault. Never leave semihosting in a release image.
- Each call halts the core; on real probes it is very slow and destroys real-time behaviour.
- Enabling it in QEMU gives the guest access to host files: only run code you trust.
- Forgetting to enable it looks like a hang or fault at the first print.

## Related

- [[printf-debugging-and-logging]]
- [[newlib-and-syscalls]]
- [[openocd-and-debug-probes]]
- [[hardfault-debugging]]
- [[uart]]
- [[firmware-testing-strategies]]
