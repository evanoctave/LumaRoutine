<!-- Keep this short and current. Record why, and link ADRs for individual decisions. -->

# {{project_name}}: architecture

{{description}}

## Context

Firmware for one Cortex-M core. The only external interface is a text console (UART0); under
QEMU the exit status is also reported to the host. Out of scope so far: interrupts from
peripherals, low-power modes, persistent storage, firmware update.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| producer task (priority 1) | Send a numbered message every 100 ms; never blocks on a full queue | queue |
| consumer task (priority 2) | Receive, count gaps, print; sole console writer | queue, sequence, board |
| sequence | Count skipped numbers | nothing |
| hooks | Report a kernel-detected fault and stop | board |
| board | Console and exit | hardware registers |

## Data flow

```mermaid
flowchart LR
    producer[producer task] -->|sequence number| queue[queue, 4 entries]
    queue --> consumer[consumer task]
    consumer -->|text| uart[UART0]
```

## Decisions

- Records are kept as described in [adr/0001](adr/0001-record-architecture-decisions.md).
- Kernel objects are allocated with `heap_4` during start-up only, never afterwards, so the heap
  cannot fragment at run time and a shortage shows up at boot.
- One console writer instead of a mutex. A second writer needs a mutex or a logging task.

## Risks

| Risk | Effect if it happens | How we would notice | Mitigation |
|---|---|---|---|
| A task stack is too small | Memory corruption | Overflow hook, though not in every case | Measure with `uxTaskGetStackHighWaterMark()` |
| Queue fills | Messages dropped | Consumer reports missed count | Raise consumer priority or queue length |
| Emulator differs from silicon | Timing or peripheral bugs stay hidden | Only on real hardware | Test on the target board before relying on it |
