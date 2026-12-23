---
id: kb-nonvolatile-storage
title: Nonvolatile Storage
type: note
domain: embedded
tags: [eeprom, storage, settings]
difficulty: 3
status: draft
prerequisites: [kb-flash-memory-and-wear]
next: []
verified: false
updated: 2026-12-23
aliases: [EEPROM emulation, persistent settings, NVM]
sources: [tb-4-15-bootloaders, tb-4-22-firmware-architecture-patterns]
---

# Nonvolatile Storage

Nonvolatile memory (NVM) keeps data without power. Firmware uses it for settings, calibration, counters and crash records. The engineering problem is not writing bytes; it is that power can fail halfway, and the data must still be either the old value or the new one.

## Choices

| Medium | Update unit | Notes |
|---|---|---|
| Internal flash | Program words, erase sectors | Free, but large sectors and limited endurance |
| External EEPROM (electrically erasable programmable read-only memory) | Byte or page | Far higher endurance than typical MCU flash; page-write wrap and write-cycle delay per datasheet |
| FRAM (ferroelectric RAM) | Byte | Very high endurance, fast writes, small and costlier |
| External NOR flash, SD card | Sector or block | Large logs and images; usually wants a file system |
| RTC backup registers, backup SRAM | Word, byte | STM32F446: 20 backup registers and 4 KB backup SRAM; kept only while the backup supply lasts |

RTC is the real-time clock; SD is Secure Digital.

## A record that survives power loss

Append records, or alternate between two slots. Each carries a sequence number and a CRC (cyclic redundancy check). On boot, take the valid record with the newest sequence number.

```c
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t seq;
    uint32_t value;
    uint32_t crc;   /* over seq and value, computed by the caller */
} record_t;

/* Wrap-safe "a is newer than b" for sequence numbers less than 2^31 apart. */
static bool seq_newer(uint32_t a, uint32_t b)
{
    return a != b && (a - b) < 0x80000000u;
}

/* Returns the slot to load: 0, 1, or -1 if neither is valid. */
int pick_slot(const record_t *a, bool a_ok, const record_t *b, bool b_ok)
{
    if (a_ok && b_ok) return seq_newer(b->seq, a->seq) ? 1 : 0;
    if (a_ok) return 0;
    if (b_ok) return 1;
    return -1;
}
```

Write the new record to the slot **not** currently in use, then verify it.

## Pitfalls

- Overwriting the only copy.
- Writing a raw `struct` with no version field; the next firmware release misreads it. Padding and byte order also leak into the stored format.
- A CRC choice where an all-zero or all-`0xFF` blank region passes as valid.
- No defaults and range checks when nothing valid is found.
- Saving on every change of a fast-moving value: rate-limit or save on power-fail warning.

## Related

- [[flash-memory-and-wear]]
- [[crc]]
- [[struct-padding-and-alignment]]
- [[serialization-and-byte-order]]
- [[brown-out-detection]]
- [[key-storage-and-secure-elements]]
