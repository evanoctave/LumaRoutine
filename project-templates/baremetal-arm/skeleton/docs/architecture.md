# {{project_name}}: architecture

{{description}}

## Context

A single firmware image for a Cortex-M4, developed against QEMU's `mps2-an386`. No vendor
headers, no C library, no RTOS.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| `linker/cortex-m4.ld` | Where code, data and stack live | The target's memory map |
| `src/startup.c` | Vector table, `.data`/`.bss` setup, call `main` | Linker symbols |
| `src/uart.c` | Console output (hardware dependent) | CMSDK APB UART |
| `src/format.c` | Number formatting (hardware independent) | C headers only |
| `src/semihost.h` | Text and exit status to the emulator or debugger | A host that handles `BKPT 0xAB` |
| `src/main.c` | Application | `uart`, `format` |

## Data flow

```mermaid
flowchart LR
    reset[Reset vector] --> startup[startup.c] --> main[main.c]
    main -->|number| format[format.c]
    main -->|characters| uart[uart.c] -->|serial| host[Host terminal]
    startup -->|exit status, semihosting| host
```

## Decisions

See [adr/](adr/).

- [0001](adr/0001-record-architecture-decisions.md): record decisions.

## Risks

| Risk | Effect if it happens | How we would notice | Mitigation |
|---|---|---|---|
| Emulator differs from the real chip | Works in QEMU, fails on the board | Bring-up on hardware | Keep hardware code small and separate; test on the board early |
| Stack grows into `.bss` | Corrupted variables, odd faults | Watchpoint at `_ebss`, `-fstack-usage` | Raise `_min_stack_size`; avoid large locals |
