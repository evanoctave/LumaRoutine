---
id: kb-symmetric-vs-asymmetric-crypto
title: "Symmetric and asymmetric cryptography"
type: note
domain: security
tags: [security, cryptography]
difficulty: 3
status: draft
prerequisites: [kb-cia-triad]
next: [kb-hashing-and-macs, kb-firmware-signing]
verified: false
updated: 2026-12-23
aliases: [public key cryptography, AES, elliptic curve]
sources: [tb-6-18-security-fundamentals, tb-4-26-firmware-security]
---

# Symmetric and asymmetric cryptography

**Symmetric** cryptography uses one secret key on both sides. **Asymmetric** (public-key) cryptography uses a key pair: a public key that may be published and a private key that must not be. Symmetric is small and fast; asymmetric solves the problem of giving keys to strangers and of proving origin.

| Job | Symmetric | Asymmetric |
|---|---|---|
| Confidentiality | AES-GCM, ChaCha20-Poly1305 | Used to agree a key, rarely to encrypt data |
| Integrity and origin | HMAC, AES-CMAC | ECDSA, Ed25519, RSA signatures |
| Key establishment | Pre-shared | ECDH (elliptic-curve Diffie-Hellman), X25519 |
| Third party can verify without forging | No | Yes |

(AES: Advanced Encryption Standard; GCM: Galois/Counter Mode; HMAC and CMAC: hash-based and cipher-based message authentication codes; RSA: Rivest-Shamir-Adleman.)

Roughly 128-bit security (NIST SP 800-57 Part 1): AES-128, ECC P-256, RSA-3072, SHA-256 against collisions.

Real protocols are **hybrid**: an ephemeral key exchange, authenticated by signatures or certificates, derives symmetric keys that protect the traffic. That is the shape of TLS (Transport Layer Security, [[tls-basics]]) and SSH (Secure Shell).

Use **authenticated encryption with associated data** (AEAD). It takes key, nonce, plaintext and unencrypted-but-protected header, and returns ciphertext plus a tag. Decryption must fail, and release nothing, if the tag is wrong.

## Pitfalls

- Reusing a nonce with the same key in GCM or ChaCha20-Poly1305. It destroys security; with a counter, persist it across resets.
- Electronic codebook (ECB) mode: equal plaintext blocks give equal ciphertext blocks.
- Unauthenticated key exchange, which a man in the middle can sit inside.
- Writing your own primitive. Use a maintained library (for example Mbed TLS, libsodium).
- Assuming long-lived public-key algorithms are safe forever: a large quantum computer would break RSA and elliptic-curve schemes; NIST published post-quantum standards in 2024 (FIPS 203, 204, 205).

## Related

- [[hashing-and-macs]]
- [[firmware-signing]]
- [[random-number-generation]]
- [[key-storage-and-secure-elements]]
- [[tls-basics]]
