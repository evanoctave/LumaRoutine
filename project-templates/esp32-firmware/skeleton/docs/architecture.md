<!-- Keep this short and current. Record why, and link ADRs for individual decisions. -->

# {{project_name}}: architecture

{{description}}

## Context

An ESP32 running ESP-IDF (FreeRTOS underneath). Today its only output is the serial console.
Add here what the device connects to and what is out of scope.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| `main` | Task loop, time source, logging, hardware access | ESP-IDF, `app_logic` |
| `components/app_logic` | Decisions that need no hardware | C standard headers only |

## Data flow

```mermaid
flowchart LR
    tick[FreeRTOS tick] -->|now in ms| logic[app_logic]
    logic -->|on or off| main[main]
    main -->|log line| console[Serial console]
```

The rule that keeps this testable: time and inputs are passed into `app_logic` as arguments,
and it returns decisions. It never calls ESP-IDF.

## Decisions

See [adr/](adr/). One line per decision here, with a link.

## Risks

| Risk | Effect if it happens | How we would notice | Mitigation |
|---|---|---|---|
| Logic is correct on the host but not on the chip (stack size, timing, concurrency) | Crash or wrong behaviour in the field | Only by running on a board | Test on hardware before each release and record it |
