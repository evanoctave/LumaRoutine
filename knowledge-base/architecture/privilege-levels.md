---
id: kb-privilege-levels
title: Privilege Levels
type: note
domain: architecture
tags: [privilege, security, os]
difficulty: 3
status: draft
prerequisites: [kb-cortex-m-registers]
next: [kb-system-calls]
verified: false
updated: 2026-12-23
aliases: [user mode, kernel mode, CPU modes]
sources: [tb-3-02-arm-cortex-m-architecture, tb-6-06-system-calls]
---

# Privilege Levels

Privilege levels are processor modes that restrict which instructions and memory code may use. Trusted code (kernel) runs privileged; everything else runs unprivileged and must ask through a controlled entry point, so a bug or attack in it cannot reconfigure the machine.

| Architecture | Levels | Controlled entry |
|---|---|---|
| Cortex-M | privileged, unprivileged | `SVC` instruction (SVCall exception) |
| AArch64 | EL0 user, EL1 kernel, EL2 hypervisor, EL3 secure monitor | `SVC`, `HVC`, `SMC` |
| x86 | rings 0-3; Linux uses 0 and 3 | `syscall` |
| RISC-V | U, S, M | `ecall` |

Cortex-M has two *modes* that combine with privilege:

| Mode | Privilege | Stack |
|---|---|---|
| Thread (normal code) | either, set by `CONTROL.nPRIV` | MSP or PSP |
| Handler (exceptions) | always privileged | MSP |

After reset the core is in privileged Thread mode, and simple firmware stays there. Unprivileged code cannot access the System Control Space registers (NVIC, SCB, SysTick), and its `CPSID` or `MSR` writes to mask registers have no effect. Privilege alone does not protect RAM or peripherals: that needs the MPU (Memory Protection Unit).

```c
/* ARM only */
/* Drop Thread mode to unprivileged. Returning to privileged
   requires an exception handler to clear CONTROL.nPRIV. */
void drop_privilege(void)
{
    __asm__ volatile (
        "mrs r0, control      \n"
        "orr r0, r0, #1       \n"
        "msr control, r0      \n"
        "isb                  \n"
        : : : "r0", "memory");
}
```

## Pitfalls

- Running every RTOS task privileged and believing the MPU protects the kernel.
- An `SVC` handler that trusts a pointer passed by unprivileged code and writes through it with privilege. Validate the range.
- Calling `SVC` from a handler of equal or higher priority than SVCall: it escalates to HardFault.
- Confusing Linux `root` (a user identity) with processor kernel mode: a root process still runs in user mode.

## Related

[[cortex-m-registers]] · [[system-calls]] · [[kernel-vs-user-space]] · [[least-privilege]] · [[virtual-memory]]
