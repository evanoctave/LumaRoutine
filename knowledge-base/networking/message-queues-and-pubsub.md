---
id: kb-message-queues-and-pubsub
title: "Message queues and publish/subscribe"
type: note
domain: networking
tags: [networking, distributed-systems, messaging]
difficulty: 3
status: draft
prerequisites: [kb-idempotency-and-retries]
next: [kb-backpressure]
verified: false
updated: 2026-12-23
aliases: [pub/sub, message broker]
sources: [tb-6-17-distributed-systems-fundamentals, tb-6-13-application-protocols-and-mqtt]
---

# Message queues and publish/subscribe

A message queue or broker sits between senders and receivers so they need not run at the same speed or time. In a **work queue** each message is processed by one of several consumers. In **publish/subscribe** each message on a topic is delivered to every subscriber of that topic.

```text
work queue:   producer -> [ q ] -> consumer A    (each message to one of A or B)
                                -> consumer B
pub/sub:      publisher -> topic -> subscriber A (each gets every message)
                                 -> subscriber B
```

## Delivery guarantees

| Guarantee | Behavior | [[mqtt]] QoS |
|---|---|---|
| At most once | May be lost, never repeated | 0 |
| At least once | Not lost while state is kept, may repeat | 1 |
| Exactly once | Protocol handshake removes repeats between two parties | 2 |

QoS (quality of service) in MQTT applies to one hop, client to broker or broker to client, and the delivery to a subscriber is limited by its subscription's QoS. End-to-end "exactly once" effect still needs an [[idempotency-and-retries|idempotent]] consumer.

## Design questions to answer

| Question | Why |
|---|---|
| Does the queue survive a broker restart? | In-memory queues lose data |
| When does the consumer acknowledge? | Before processing loses work on a crash; after processing may repeat it |
| What order is guaranteed? | Usually only within one queue or partition, and redelivery reorders |
| What happens when it is full? | Block, reject or drop ([[backpressure]]) |
| What about a message that always fails? | Move it to a dead-letter queue after N tries |

MQTT is a lightweight pub/sub protocol common on devices, with hierarchical topics such as `lab/bench1/temperature`, retained messages (the last value is sent to new subscribers) and a Last Will published when a client disconnects ungracefully. Inside one firmware image or process the same idea appears as [[queues-and-message-passing|RTOS queues]] and [[event-queues]].

## Pitfalls

- Treating a topic as storage: a subscriber that was away normally receives nothing unless the session or log was configured to keep it.
- Retaining command messages, so a reconnecting device executes an old command.
- Unbounded queues, which turn overload into growing latency and then memory exhaustion.
- Competing consumers where order matters.
- No schema or version field, so one producer update breaks consumers ([[protocol-versioning]]).
- An unauthenticated broker reachable from the network. Require credentials and [[tls-basics|TLS]], and restrict topics per client ([[least-privilege]]).

## Related

[[mqtt]] · [[producer-consumer]] · [[event-queues]] · [[queues-and-message-passing]] · [[backpressure]] · [[idempotency-and-retries]] · [[moc-networking]]
