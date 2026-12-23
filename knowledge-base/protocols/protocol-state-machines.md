---
id: kb-protocol-state-machines
title: "Protocol state machines"
type: note
domain: embedded
tags: [state-machine, protocol-design]
difficulty: 3
status: draft
prerequisites: [kb-state-machines]
next: [kb-acknowledgement-and-retry]
verified: false
updated: 2026-12-23
aliases: [protocol FSM]
sources: [tb-1-09-function-pointers-callbacks-state-machines, tb-4-22-firmware-architecture-patterns]
---

# Protocol state machines

A protocol state machine is an explicit list of the states a communication endpoint can be in, the events it can receive (message, timeout, local request, error), and for every state and event pair the action and next state. It replaces scattered flags and makes the illegal cases visible, which is where protocol bugs live.

## Example: a request link

```mermaid
stateDiagram-v2
    [*] --> Disconnected
    Disconnected --> Connecting: open / send HELLO
    Connecting --> Ready: HELLO_ACK
    Connecting --> Disconnected: retries exhausted
    Ready --> Waiting: request / send REQ
    Waiting --> Ready: matching RESP
    Waiting --> Waiting: timeout, retries left / resend
    Waiting --> Disconnected: timeout, no retries left
```

The diagram shows the normal paths. The table forces a decision for the rest:

| State \ event | RESP | timeout | peer HELLO |
|---|---|---|---|
| Disconnected | ignore | cannot occur | reply or ignore (decide) |
| Connecting | ignore | resend HELLO | decide |
| Ready | stale: drop, count | cannot occur | peer rebooted: reset sequence |
| Waiting | match sequence | resend or fail | fail request, resynchronise |

## Implementation shape

Keep the transition logic a pure function of state and event so it can be tested on a host with no hardware.

```c
typedef enum { ST_DOWN, ST_CONNECTING, ST_UP } link_state;
typedef enum { EV_OPEN, EV_HELLO_ACK, EV_GIVE_UP } link_event;

link_state link_next(link_state s, link_event e)
{
    switch (s) {
    case ST_DOWN:
        return e == EV_OPEN ? ST_CONNECTING : s;
    case ST_CONNECTING:
        if (e == EV_HELLO_ACK) return ST_UP;
        return e == EV_GIVE_UP ? ST_DOWN : s;
    case ST_UP:
        return e == EV_GIVE_UP ? ST_DOWN : s;
    }
    return ST_DOWN;
}
```

Keep byte-level framing (finding frames) as a separate, lower machine from session logic (what a message means now).

## Pitfalls

- No exit from a waiting state: every wait needs a timeout.
- Forgetting that the peer can reboot at any moment and both sides must resynchronise.
- Accepting a late response to an earlier request because there is no sequence number.
- A `default:` case that silently swallows new enum values and suppresses the compiler's `-Wswitch` warning.
- Running transitions from both an interrupt and the main loop without an [[event-queues|event queue]].

## Related

- [[state-machines]]
- [[table-driven-state-machines]]
- [[acknowledgement-and-retry]]
- [[heartbeat-and-liveness]]
- [[packet-framing-strategies]]
