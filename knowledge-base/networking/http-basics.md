---
id: kb-http-basics
title: "HTTP basics"
type: note
domain: networking
tags: [networking, http, application-layer]
difficulty: 2
status: draft
prerequisites: [kb-tcp]
next: [kb-websockets]
verified: false
updated: 2026-12-23
aliases: [HTTP, Hypertext Transfer Protocol]
sources: [tb-6-13-application-protocols-and-mqtt]
---

# HTTP basics

The Hypertext Transfer Protocol (HTTP) is a request/response protocol: a client sends a method, a target, headers and an optional body; the server answers with a status code, headers and an optional body. Each request carries what the server needs to process it (the protocol is stateless). Meaning is defined in RFC 9110 and the HTTP/1.1 text format in RFC 9112. HTTP/1.1 and HTTP/2 run over [[tcp|TCP]]; HTTP/3 runs over QUIC on [[udp|UDP]].

## HTTP/1.1 on the wire

Lines end in CR LF (`\r\n`). An empty line ends the headers. The body below is exactly 16 bytes.

```text
POST /readings HTTP/1.1
Host: example.com
Content-Type: application/json
Content-Length: 16

{"temp_c": 21.5}
```

```text
HTTP/1.1 201 Created
Location: /readings/42
Content-Length: 0

```

## Methods

| Method | Use | Safe (read-only) | Idempotent |
|---|---|---|---|
| GET, HEAD | fetch (HEAD: headers only) | yes | yes |
| PUT | replace the resource at this URL | no | yes |
| DELETE | remove | no | yes |
| POST | create or process | no | no |
| PATCH | partial change | no | not guaranteed |

Idempotent means repeating the request has the same intended effect as sending it once, which decides what may be retried ([[idempotency-and-retries]]).

## Status classes

| Class | Meaning | Common codes |
|---|---|---|
| 2xx | success | 200, 201, 204 |
| 3xx | redirect or cache | 301, 302, 304 |
| 4xx | the request is wrong | 400, 401, 403, 404, 429 |
| 5xx | the server failed | 500, 502, 503, 504 |

401 means not authenticated; 403 means refused even though the server understood who is asking.

## Debugging

```sh
curl -v http://example.com/
curl -sS -X POST -H 'Content-Type: application/json' -d '{"temp_c": 21.5}' http://example.com/readings
```

## Pitfalls

- Assuming one `recv()` returns the whole response. TCP is a byte stream: read until the headers end, then use `Content-Length` or chunked transfer coding to find the end of the body ([[sockets-api]]).
- Omitting `Host`, which HTTP/1.1 requires.
- Computing `Content-Length` with the C string terminator included, or in characters instead of bytes.
- Retrying a timed-out POST blindly; the server may already have done the work.
- Sending credentials over plain HTTP. Use [[tls-basics|TLS]].
- Using HTTP for tiny frequent device messages without considering header overhead; [[mqtt]] is often a better fit.

## Related

[[tcp]] · [[tls-basics]] · [[websockets]] · [[dns]] · [[mqtt]] · [[idempotency-and-retries]] · [[network-troubleshooting-tools]] · [[moc-networking]]
