---
id: kb-tls-basics
title: "TLS basics"
type: note
domain: networking
tags: [networking, security, tls]
difficulty: 3
status: draft
prerequisites: [kb-tcp]
next: [kb-http-basics]
verified: false
updated: 2026-12-23
aliases: [Transport Layer Security, TLS]
sources: [tb-6-18-security-fundamentals, tb-6-13-application-protocols-and-mqtt]
---

# TLS basics

Transport Layer Security (TLS) is a layer between an application protocol and [[tcp|TCP]] that gives three properties: **confidentiality** (an observer cannot read the bytes), **integrity** (changes are detected) and **authentication** (the client can check that it reached the server named in a certificate). HTTPS is HTTP inside TLS. DTLS is the variant for datagrams over [[udp|UDP]].

## Handshake (TLS 1.3, RFC 8446)

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server
    C->>S: ClientHello (versions, cipher suites, key share, server name)
    S->>C: ServerHello (key share), then encrypted Certificate, CertificateVerify, Finished
    C->>S: Finished
    C->>S: Application data
```

The full handshake costs one round trip on top of the TCP handshake. An ephemeral Diffie-Hellman exchange creates the session keys, so stealing the server's long-term key later does not decrypt recorded traffic (forward secrecy). The long-term key only signs. See [[symmetric-vs-asymmetric-crypto]] and [[hashing-and-macs]].

## What the client must check

| Check | If skipped |
|---|---|
| Certificate chain ends at a trusted root | Anyone can present a self-made certificate |
| Certificate name matches the host you meant | Any valid certificate for any domain is accepted |
| Current time is inside the validity period | Expired certificates pass, or valid ones fail |
| Proof of private key (done by the TLS library) | Not something you write yourself |

Inspect a server from a shell:

```sh
openssl s_client -connect example.com:443 -servername example.com -verify_return_error </dev/null
```

`-servername` sets Server Name Indication (SNI), which a server hosting several names needs to choose the certificate. This command does not by itself compare the certificate name with the host; add `-verify_hostname example.com`.

## Embedded notes

A device with no battery-backed clock boots with a wrong date and rejects good certificates until it has done [[time-synchronization]]. A TLS stack costs significant flash and RAM (mbedTLS is the one shipped in ESP-IDF). Key generation needs a real entropy source ([[random-number-generation]]), and device private keys need protection ([[key-storage-and-secure-elements]]).

## Pitfalls

- Disabling certificate verification to "get it working" and shipping it. The link is then open to an active man in the middle.
- Embedding one server certificate in firmware with no update path: the device stops connecting when it expires. Pin a root or keep two pins, and plan rotation with [[firmware-update-strategies]].
- Assuming TLS hides who you talk to. IP addresses, traffic sizes, timing and normally the SNI name remain visible.
- Treating 0-RTT early data as safe. It can be replayed, so send only requests that are safe to repeat ([[idempotency-and-retries]]).
- Writing your own cryptography or TLS. Use a maintained library.

## Related

[[tcp]] · [[http-basics]] · [[mqtt]] · [[symmetric-vs-asymmetric-crypto]] · [[random-number-generation]] · [[time-synchronization]] · [[threat-modeling]] · [[moc-networking]]
