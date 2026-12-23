---
id: kb-mqtt
title: "MQTT"
type: note
domain: networking
tags: [mqtt, publish-subscribe, iot]
difficulty: 2
status: draft
prerequisites: [kb-tcp]
next: []
verified: false
updated: 2026-12-23
aliases: [Message Queuing Telemetry Transport]
sources: [tb-6-13-application-protocols-and-mqtt, tb-4-27-wireless-and-embedded-networking]
---

# MQTT

MQTT (originally Message Queuing Telemetry Transport) is a lightweight publish/subscribe protocol over [[tcp]]. Clients never address each other: they publish messages to named topics on a broker, which forwards them to subscribers. It suits devices on slow or unreliable links. The registered ports are 1883 plain and 8883 over [[tls-basics|TLS]]. The OASIS standards in common use are versions 3.1.1 and 5.0.

```mermaid
sequenceDiagram
    participant S as Sensor
    participant B as Broker
    participant D as Dashboard
    D->>B: SUBSCRIBE site/+/temp
    S->>B: PUBLISH site/lab/temp (QoS 1)
    B-->>S: PUBACK
    B->>D: PUBLISH site/lab/temp
```

## Essentials

| Feature | Meaning |
|---|---|
| Topic | hierarchical string split by `/` |
| `+` | matches exactly one level in a subscription |
| `#` | matches all remaining levels; must be last |
| QoS 0 | at most once: no acknowledgement |
| QoS 1 | at least once: PUBACK, duplicates possible |
| QoS 2 | exactly once: PUBREC, PUBREL, PUBCOMP |
| Retained message | broker keeps the last one per topic for new subscribers |
| Will | message the broker publishes if the client vanishes without a clean DISCONNECT |
| Keep alive | maximum quiet time; the broker drops a client silent for 1.5 times this |

Quality of service (QoS) applies per hop. Delivery to a subscriber uses the lower of the publish QoS and the subscription's granted QoS.

Each packet starts with one byte of type and flags, then a 1 to 4 byte variable-length "remaining length" (maximum 268,435,455).

## Pitfalls

- Treating QoS 2 as end-to-end exactly-once processing. Your application can still crash after receipt; make actions idempotent, see [[idempotency-and-retries]].
- Retaining a command, so a rebooting device executes an old "open valve". Retain state, not commands.
- Two clients with the same client identifier: the broker disconnects the older one, and both may reconnect forever.
- Subscribing to `#` in production.
- Assuming messages published while you were offline are kept. That needs a persistent session and QoS above 0.
- Blocking inside the message callback, which stalls keep-alive processing in many libraries.
- Running a broker without authentication and TLS on a reachable network.

## Related

- [[message-queues-and-pubsub]]
- [[heartbeat-and-liveness]]
- [[tcp]]
- [[tls-basics]]
- [[backpressure]]
