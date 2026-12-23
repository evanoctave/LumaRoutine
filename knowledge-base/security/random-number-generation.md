---
id: kb-random-number-generation
title: "Random number generation"
type: note
domain: security
tags: [security, random, entropy, cryptography]
difficulty: 2
status: draft
prerequisites: [kb-symmetric-vs-asymmetric-crypto]
next: []
verified: false
updated: 2026-12-23
aliases: [TRNG, CSPRNG, entropy]
sources: [tb-6-18-security-fundamentals, tb-4-26-firmware-security]
---

# Random number generation

Keys, nonces, salts and session tokens must be **unpredictable**. That requires a cryptographically secure pseudo-random number generator (CSPRNG) seeded from a physical entropy source, usually a true random number generator (TRNG). `rand()` is neither.

| Platform | Use |
|---|---|
| Linux | `getrandom(2)` or read `/dev/urandom` |
| macOS, BSD | `arc4random_buf` |
| Python | `secrets` module, never `random` |
| STM32F405 | On-chip RNG peripheral (`RNG` in the CMSIS header) |
| STM32F446 | **No RNG peripheral** (none in `stm32f446xx.h`) |
| ESP32 | `esp_random`; read the ESP-IDF conditions on when it is truly random |

Portable host code, plus an unbiased range reduction:

```c
#include <stdint.h>
#include <stdio.h>

int random_bytes(void *buf, size_t n)   /* 0 on success */
{
    FILE *f = fopen("/dev/urandom", "rb");
    if (f == NULL) {
        return -1;
    }
    size_t got = fread(buf, 1, n, f);
    fclose(f);
    return got == n ? 0 : -1;
}

int random_below(uint32_t bound, uint32_t *out)   /* 0 <= *out < bound */
{
    if (bound == 0) {
        return -1;
    }
    uint32_t skip = (0u - bound) % bound;         /* 2^32 mod bound */
    uint32_t r;
    do {
        if (random_bytes(&r, sizeof r) != 0) {
            return -1;
        }
    } while (r < skip);
    *out = r % bound;
    return 0;
}
```

On a part without a TRNG, options are a secure element, a secret seed provisioned in the factory and advanced in non-volatile storage, or choosing a different microcontroller.

## Pitfalls

- Seeding from time, the unique device ID or a fixed value: all guessable.
- Treating raw analog-to-digital converter noise as keys without analysis and conditioning.
- Ignoring TRNG error flags (`SECS`, `CECS` in `RNG_SR` on STM32F405).
- `r % bound` without rejection, which favours small values.
- Cloned virtual machines or first boot reusing the same state.

## Related

- [[symmetric-vs-asymmetric-crypto]]
- [[key-storage-and-secure-elements]]
- [[password-hashing]]
- [[adc-basics]]
