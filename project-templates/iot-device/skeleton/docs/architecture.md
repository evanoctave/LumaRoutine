<!-- Keep this short and current. Record why, and link ADRs for individual decisions. -->

# {{project_name}}: architecture

{{description}}

## Context

One ESP32 device, one Wi-Fi access point, one MQTT broker. Consumers subscribe at the broker;
they are outside this repository, as is broker administration.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| `main` | Wi-Fi station, MQTT client, event queue, main loop | ESP-IDF, `device_logic` |
| `components/device_logic` | Sampling schedule, reconnect backoff, link state, formatting | C standard library |
| `host_sim` | Same logic on the computer, publishing with `mosquitto_pub` | `device_logic`, POSIX |

## Data flow

```mermaid
flowchart LR
    wifi[Wi-Fi and IP events] -->|link event| queue[FreeRTOS queue]
    mqtt[MQTT client events] -->|link event| queue
    queue --> loop[app_main loop]
    loop <-->|state and decisions| logic[device_logic]
    loop -->|JSON, QoS 1| broker[MQTT broker]
```

- Only the `app_main` task reads or writes the link state.
- Wi-Fi reconnects are started by the application with exponential backoff (1 s to 60 s).
  Broker reconnects are left to the MQTT client.
- Samples taken while offline are dropped; `seq` gaps make that visible to consumers.

## Decisions

See [adr/](adr/). One line per decision here, with a link.

## Risks

| Risk | Effect if it happens | How we would notice | Mitigation |
|---|---|---|---|
| Plain `mqtt://` on an untrusted network | Credentials and data readable | Not from the device | Use `mqtts://` with certificate checks |
| Many devices retry at the same moment after an outage | Load spike on the access point or broker | Connection failures in logs | Add random jitter to the backoff |
| Two devices share an identifier | They disconnect each other repeatedly | Broker log | Unique identifier per device |
