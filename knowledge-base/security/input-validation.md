---
id: kb-input-validation
title: "Input validation"
type: note
domain: security
tags: [security, defensive, parsing]
difficulty: 2
status: draft
prerequisites: [kb-memory-safety-vulnerabilities]
next: [kb-secure-coding-in-c]
verified: false
updated: 2026-12-23
aliases: [validation, trust boundary checks]
sources: [tb-1-12-defensive-c-and-coding-standards, tb-6-18-security-fundamentals]
---

# Input validation

Input validation is checking, **at the trust boundary and before use**, that external data has an acceptable type, length, range and state, and rejecting it otherwise. External means anything you did not compute yourself: network and radio bytes, serial commands, files, sensor values, flash contents, command-line arguments.

Order of checks: length, then structure, then ranges, then meaning (is this command allowed now, from this sender?). Prefer an allow-list of what is valid over a block-list of bad patterns.

```c
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

/* Accept only a complete decimal number in [min, max]. */
int parse_u16(const char *s, uint16_t min, uint16_t max, uint16_t *out)
{
    if (s == NULL || *s < '0' || *s > '9') {
        return -1;                      /* also rejects "", " 1", "-1" */
    }
    char *end;
    unsigned long v = strtoul(s, &end, 10);
    if (*end != '\0' || v < min || v > max) {
        return -1;                      /* ULONG_MAX on overflow fails here */
    }
    *out = (uint16_t)v;
    return 0;
}

/* Is [offset, offset + n) inside a buffer of len bytes? No wraparound. */
int range_ok(size_t offset, size_t n, size_t len)
{
    return offset <= len && n <= len - offset;
}
```

Writing `offset + n <= len` instead is wrong: the sum can wrap ([[integer-overflow-in-c]]).

On failure: change no state, count the error, and resynchronise or drop the connection in a defined way. Parse into a local structure and commit it only when everything passed.

## Pitfalls

- `atoi`: no error reporting.
- Using a length or index before checking it, or checking it in a different variable width than it is used.
- Validating on the client only.
- Floating-point input without rejecting NaN and infinity (`isfinite`): comparisons with NaN are false, so `if (x > limit) reject();` accepts it.
- `assert` as validation: it disappears with `NDEBUG`, and on a device a reset on bad input is a denial of service.

## Related

- [[secure-coding-in-c]]
- [[memory-safety-vulnerabilities]]
- [[defensive-firmware-programming]]
- [[design-by-contract]]
- [[stride]]
