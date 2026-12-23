---
id: kb-password-hashing
title: "Password hashing"
type: note
domain: security
tags: [security, passwords, authentication]
difficulty: 2
status: draft
prerequisites: [kb-hashing-and-macs]
next: []
verified: false
updated: 2026-12-23
aliases: [Argon2, bcrypt, scrypt, PBKDF2]
sources: [tb-6-18-security-fundamentals]
---

# Password hashing

Password hashing stores a **salted, deliberately slow** verifier instead of the password, so that a stolen database costs an attacker real work per guess per user.

| Function | Specification | Note |
|---|---|---|
| Argon2id | RFC 9106 | Preferred for new designs; memory-hard |
| scrypt | RFC 7914 | Memory-hard |
| bcrypt | Original 1999 paper | Only the first 72 bytes of the password are used |
| PBKDF2 | RFC 8018 | Not memory-hard; use a very high iteration count |

RFC 9106 recommends Argon2id with 1 pass, 4 lanes and 2 GiB of memory, or, where memory is constrained, 3 passes, 4 lanes and 64 MiB. Tune to your server and re-check current guidance.

Store algorithm, parameters, salt and digest together so parameters can be raised later. A scrypt illustration (memory is $128 \cdot r \cdot n$ bytes, here 16 MiB):

```python
import hashlib, hmac, os

N, R, P = 2**14, 8, 1

def make(password: str):
    salt = os.urandom(16)
    return salt, hashlib.scrypt(password.encode(), salt=salt, n=N, r=R, p=P)

def verify(password: str, salt: bytes, digest: bytes) -> bool:
    again = hashlib.scrypt(password.encode(), salt=salt, n=N, r=R, p=P)
    return hmac.compare_digest(again, digest)
```

`hashlib.scrypt` exists only if Python was built against a suitable OpenSSL.

A **salt** is random, unique per password and not secret: it defeats precomputed tables and hides that two users chose the same password. A **pepper** is an extra secret held outside the database.

On a small microcontroller these memory costs are impossible. Prefer not to store human passwords there: use per-device keys, or a long random token, and rate-limit attempts.

## Pitfalls

- Fast hashes (SHA-256, MD5), even salted.
- One global salt.
- A default password shared by all units of a product.
- Encrypting passwords instead of hashing: whoever has the key has all of them.
- No limit on online guessing.

## Related

- [[hashing-and-macs]]
- [[random-number-generation]]
- [[ssh-hardening]]
- [[key-storage-and-secure-elements]]
