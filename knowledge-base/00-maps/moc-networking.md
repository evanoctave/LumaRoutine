---
id: kb-moc-networking
title: "Map of content: networking"
type: moc
domain: networking
tags: [networking, moc]
difficulty: 1
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [networking map]
sources: [tb-4-27-wireless-and-embedded-networking, tb-6-11-tcp-ip-networking, tb-6-12-socket-programming, tb-6-13-application-protocols-and-mqtt, tb-6-14-network-troubleshooting, tb-6-17-distributed-systems-fundamentals, tb-6-18-security-fundamentals]
---

# Map of content: networking

Start at [[HOME]] for other disciplines. This map covers every note in the vault's `networking/` directory.

## Layers, links and addressing

- [[osi-and-tcp-ip-models]]: open this when you need to decide which layer a problem or device belongs to.
- [[ethernet-and-mac]]: open this when you are reading a frame, a MAC address or an MTU figure.
- [[vlans]]: open this when a switch port has link but no traffic, or you are separating networks.
- [[ip-addressing-and-subnetting]]: open this when you are computing a mask or asking whether two hosts share a subnet.
- [[arp]]: open this when a neighbour on your own subnet does not answer.
- [[routing-basics]]: open this when packets leave but replies never come back, or you need a static route.
- [[icmp]]: open this when you are interpreting ping, unreachable messages or traceroute.

## Configuration, names and translation

- [[dhcp]]: open this when a device has no address or a 169.254 one.
- [[dns]]: open this when a name fails or resolves to the wrong address.
- [[mdns-and-service-discovery]]: open this when you want to find a device on the LAN by name.
- [[nat]]: open this when something cannot be reached from outside, or idle connections die.
- [[time-synchronization]]: open this when timestamps from two machines disagree.

## Transport and sockets

- [[tcp]]: open this when you need the guarantees of a byte stream and its header.
- [[tcp-handshake-and-teardown]]: open this when connect is refused or times out, or sockets pile up in a state.
- [[tcp-flow-and-congestion-control]]: open this when throughput is low or small messages are delayed.
- [[udp]]: open this when you are sending datagrams or checking size limits.
- [[tcp-vs-udp-tradeoffs]]: open this when you are choosing a transport.
- [[sockets-api]]: open this when you are writing client or server code.

## Application protocols and security

- [[http-basics]]: open this when you are calling or serving a web interface.
- [[websockets]]: open this when the server must push messages to a browser or client.
- [[tls-basics]]: open this when a certificate or encrypted connection is involved.

## Wireless links

- [[wifi-basics]]: open this when an ESP32 or other device will not join or keeps dropping.
- [[bluetooth-le-basics]]: open this when you need short-range low-energy communication.
- [[lora-and-lpwan]]: open this when you need long range at very low data rate.

## Distributed systems

- [[distributed-systems-fallacies]]: open this when a design assumes the network is reliable or instant.
- [[idempotency-and-retries]]: open this when a repeated request must not act twice.
- [[message-queues-and-pubsub]]: open this when producers and consumers should be decoupled.
- [[backpressure]]: open this when a fast producer is overwhelming a slow consumer.
- [[cap-theorem]]: open this when you must choose behaviour during a partition.
- [[consensus-basics]]: open this when several nodes must agree despite failures.
- [[clock-skew-and-logical-clocks]]: open this when you need to order events across machines.

## Troubleshooting

- [[network-troubleshooting-tools]]: open this when something is broken and you need the right command.

## Suggested reading order

1. [[osi-and-tcp-ip-models]], [[ethernet-and-mac]], [[ip-addressing-and-subnetting]], [[arp]], [[routing-basics]], [[icmp]]
2. [[udp]], [[tcp]], [[tcp-handshake-and-teardown]], [[tcp-flow-and-congestion-control]], [[tcp-vs-udp-tradeoffs]], [[sockets-api]]
3. [[dhcp]], [[dns]], [[nat]], [[vlans]], [[mdns-and-service-discovery]], [[network-troubleshooting-tools]]
4. [[http-basics]], [[tls-basics]], [[websockets]], [[time-synchronization]]
5. [[wifi-basics]], [[bluetooth-le-basics]], [[lora-and-lpwan]]
6. [[distributed-systems-fallacies]], [[idempotency-and-retries]], [[backpressure]], [[message-queues-and-pubsub]], [[clock-skew-and-logical-clocks]], [[cap-theorem]], [[consensus-basics]]

## Textbook chapters

`tb-4-27-wireless-and-embedded-networking`, `tb-6-11-tcp-ip-networking`, `tb-6-12-socket-programming`, `tb-6-13-application-protocols-and-mqtt`, `tb-6-14-network-troubleshooting`, `tb-6-17-distributed-systems-fundamentals`, `tb-6-18-security-fundamentals`.

## Reference sheets

- [[sheet-tcp-ip-headers-and-ports]]
- [[sheet-linux-commands]]

## Procedures

- [[procedure-debug-network-connectivity]]

## Snippets

- [[snippet-tcp-echo-client]]
- [[snippet-udp-send-receive]]
- [[snippet-endianness-swap]]
- [[snippet-read-le-be-integers]]

## Related

- [[moc-protocols]]
- [[moc-linux]]
- [[moc-security]]
- [[glossary-networking]]
