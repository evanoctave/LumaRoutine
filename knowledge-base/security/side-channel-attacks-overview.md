---
id: kb-side-channel-attacks-overview
title: "Side-channel attacks overview"
type: note
domain: security
tags: [security, cryptography, hardware, timing]
difficulty: 3
status: draft
prerequisites: [kb-symmetric-vs-asymmetric-crypto]
next: [kb-key-storage-and-secure-elements]
verified: false
updated: 2026-12-23
aliases: [timing attack, power analysis, fault injection]
sources: [tb-4-26-firmware-security]
---

# Side-channel attacks overview

A side-channel attack recovers secrets from **how** a computation behaves (time, power draw, electromagnetic emission, cache state) rather than from a flaw in the algorithm. A related family, **fault injection**, disturbs the computation (voltage or clock glitches, electromagnetic pulses) to skip a check or produce a faulty result.

| Channel | Needs | Basic countermeasure |
|---|---|---|
| Execution time | Ability to measure responses, sometimes remotely | Constant-time code: no secret-dependent branches or table indices |
| Power and electromagnetic | Physical access, oscilloscope | Hardened libraries, masking, secure element |
| Cache and speculation | Code running on the same machine | Constant-time code, isolation, patches |
| Faults | Physical access | Redundant checks, fail closed, hardware detectors |

An early-exit comparison such as `memcmp` can take longer the more leading bytes match, which lets an attacker guess a tag byte by byte. Compare all bytes every time:

```c
#include <stddef.h>
#include <stdint.h>

/* Returns 1 if equal. Run time depends on n only; n must not be secret. */
int ct_equal(const uint8_t *a, const uint8_t *b, size_t n)
{
    uint8_t diff = 0;
    for (size_t i = 0; i < n; i++) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0;
}
```

C makes no timing promise: a compiler may transform such code. Prefer the library function (`hmac.compare_digest` in Python, `sodium_memcmp` in libsodium) and inspect the generated assembly if it matters.

For fault resistance, make "authorised" require a specific non-trivial value and check it twice, with the default path refusing.

## Pitfalls

- Believing network noise hides timing: averaging many samples removes noise.
- Different error messages or delays for "unknown user" and "wrong password".
- Early return on the first bad padding or MAC byte.
- Assuming an off-the-shelf microcontroller resists power analysis.

## Related

- [[hashing-and-macs]]
- [[key-storage-and-secure-elements]]
- [[cache-basics]]
- [[debug-port-protection]]
- [[authorized-testing-and-scope]]
