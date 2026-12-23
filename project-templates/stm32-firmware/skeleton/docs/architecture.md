# {{project_name}}: architecture

{{description}}

## Context

Firmware for the STM32F446RE on a NUCLEO-F446RE board. CMSIS headers give register names; there
is no HAL and no RTOS.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| `src/app` | What the product does; portable logic | `bsp` interface only |
| `src/bsp` | What this board provides (LED, console, tick) | `drivers`, CMSIS core |
| `src/drivers` | Peripheral register access | CMSIS device header |
| `src/startup` | Vector table, C runtime setup | Linker symbols, `IRQn_Type` |
| `linker/` | Memory map | The chip |

Dependencies point downwards only: `app` never includes a driver or a device header.

## Data flow

```mermaid
flowchart LR
    systick[SysTick 1 ms] --> bsp[bsp: millisecond count] --> app[app: heartbeat]
    app -->|LED state, text| bsp2[bsp] --> drivers[drivers] --> hw[PA5 and USART2]
```

## Decisions

See [adr/](adr/).

- [0001](adr/0001-record-architecture-decisions.md): record decisions.

## Risks

| Risk | Effect if it happens | How we would notice | Mitigation |
|---|---|---|---|
| Emulator hides hardware mistakes (no RCC or GPIO model) | Passes in QEMU, dead on the board | Board bring-up | Check clocks and pin modes in a debugger on hardware |
| Clock changed without updating `CPU_HZ` | Wrong tick rate and baud rate | Garbled console | One definition of the clock, in `bsp` |
