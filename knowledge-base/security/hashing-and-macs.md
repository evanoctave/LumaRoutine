---
id: kb-hashing-and-macs
title: "Hashes and message authentication codes"
type: note
domain: security
tags: [security, cryptography, hash, mac]
difficulty: 2
status: draft
prerequisites: [kb-cia-triad]
next: [kb-firmware-signing, kb-password-hashing]
verified: false
updated: 2026-12-23
aliases: [hash function, HMAC, MAC, SHA-256]
sources: [tb-6-18-security-fundamentals, tb-4-26-firmware-security]
---

# Hashes and message authentication codes

A **cryptographic hash** maps any input to a fixed-size digest so that it is infeasible to find an input for a given digest, or two inputs with the same digest. A **message authentication code** (MAC) is a tag computed from a message **and a secret key**, so only key holders can produce or check it.

| Tool | Key | Detects accidental change | Detects deliberate change | Proves origin |
|---|---|---|---|---|
| CRC | No | Yes | No | No |
| Hash (SHA-256) | No | Yes | Only if the digest is delivered by a trusted path | No |
| MAC (HMAC-SHA-256) | Shared | Yes | Yes | To other key holders |
| Signature | Private/public | Yes | Yes | To anyone with the public key |

(CRC: cyclic redundancy check.) SHA-256 (FIPS 180-4) gives a 32-byte digest. Finding a collision costs about $2^{n/2}$ work for an $n$-bit digest (birthday bound), so SHA-256 gives 128-bit collision resistance. MD5 and SHA-1 have practical collisions; do not use them for security.

HMAC is defined in RFC 2104. Python standard library:

```python
import hashlib
import hmac

def tag(key: bytes, message: bytes) -> bytes:
    return hmac.new(key, message, hashlib.sha256).digest()

def check(key: bytes, message: bytes, received: bytes) -> bool:
    return hmac.compare_digest(tag(key, message), received)
```

A MAC alone does not stop **replay**: include a counter or a receiver-chosen nonce inside the authenticated data and reject repeats.

## Pitfalls

- `SHA256(key || message)` as a home-made MAC. It allows length extension; use HMAC.
- Comparing tags with `memcmp`, which can leak timing ([[side-channel-attacks-overview]]).
- Concatenating variable fields without lengths, so `"ab"+"c"` and `"a"+"bc"` authenticate identically.
- Truncating tags to a few bytes to save bandwidth without analysing forgery probability.
- Hashing passwords with plain SHA-256 ([[password-hashing]]).

## Related

- [[password-hashing]]
- [[firmware-signing]]
- [[symmetric-vs-asymmetric-crypto]]
- [[sheet-crc-parameters]]
- [[side-channel-attacks-overview]]
