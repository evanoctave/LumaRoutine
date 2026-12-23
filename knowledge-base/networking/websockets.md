---
id: kb-websockets
title: "WebSockets"
type: note
domain: networking
tags: [networking, websocket, application-layer]
difficulty: 3
status: draft
prerequisites: [kb-http-basics]
next: [kb-backpressure]
verified: false
updated: 2026-12-23
aliases: [WebSocket]
sources: [tb-6-13-application-protocols-and-mqtt]
---

# WebSockets

WebSocket (RFC 6455) is a protocol that turns one HTTP connection into a long-lived, two-way **message** channel over [[tcp|TCP]]. After an HTTP upgrade, either side may send at any time. Use it for live dashboards and command channels where the server must push; use plain [[http-basics|HTTP]] when the client only asks occasionally. `wss://` is WebSocket inside [[tls-basics|TLS]].

## Opening handshake

```text
GET /live HTTP/1.1
Host: example.com
Upgrade: websocket
Connection: Upgrade
Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==
Sec-WebSocket-Version: 13
```

```text
HTTP/1.1 101 Switching Protocols
Upgrade: websocket
Connection: Upgrade
Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=
```

`Accept` is Base64 of SHA-1 of the key concatenated with a fixed GUID from the RFC. It shows the server speaks WebSocket; it authenticates nobody.

## Frame layout

```text
byte 0: FIN(1) RSV(3) OPCODE(4)
byte 1: MASK(1) LEN(7)   LEN 126 -> next 2 bytes, 127 -> next 8 bytes (big-endian)
then:   masking key (4 bytes, only if MASK=1), payload
```

Opcodes: `0x0` continuation, `0x1` text (UTF-8), `0x2` binary, `0x8` close, `0x9` ping, `0xA` pong. Client-to-server frames must be masked; server-to-client frames must not be. Control frames carry at most 125 bytes and are never fragmented.

Masking is an XOR with the 4-byte key, using the RFC's "Hello" example:

```c
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void ws_mask(uint8_t *p, size_t n, const uint8_t key[4])
{
    for (size_t i = 0; i < n; i++)
        p[i] ^= key[i % 4];          /* applying it twice restores the data */
}

int main(void)
{
    const uint8_t key[4] = {0x37, 0xfa, 0x21, 0x3d};
    uint8_t data[5] = {0x7f, 0x9f, 0x4d, 0x51, 0x58};
    ws_mask(data, sizeof data, key);
    assert(memcmp(data, "Hello", 5) == 0);
    return 0;
}
```

## Pitfalls

- Treating one TCP read as one frame. Frames split and merge across reads.
- Trusting the 64-bit length field and allocating that much. Enforce a maximum ([[input-validation]]).
- Believing masking is encryption. The key is in the frame.
- No keepalive: a dead peer or a [[nat|NAT]] timeout leaves a half-open connection. Send pings and time out ([[heartbeat-and-liveness]]).
- Unbounded send queues for slow clients ([[backpressure]]).
- Skipping the `Origin` check or authentication on a browser-facing server.
- Reconnecting immediately in a loop after a server restart ([[retry-with-backoff]]).

## Related

[[http-basics]] · [[tls-basics]] · [[tcp]] · [[mqtt]] · [[packet-framing-strategies]] · [[backpressure]] · [[heartbeat-and-liveness]] · [[moc-networking]]
