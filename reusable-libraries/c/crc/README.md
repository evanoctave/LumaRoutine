---
id: lib-c-crc
title: eos_crc - CRCs and simple checksums
type: doc
domain: embedded
tags: [library, crc, checksum, protocols, data-integrity]
verified: "make test, make SAN=1 test, make CC=clang test passed on Linux x86-64 (gcc 13.3, clang 18.1) on 2026-12-23; compiled for Cortex-M4 (arm-none-eabi-gcc 13.2), not run on hardware"
updated: 2026-12-23
---

# eos_crc - detect corrupted data with CRCs and checksums

## What it is / is not

A parametric CRC engine (any width from 1 to 32 bits), const lookup tables for the common
algorithms, and four simple checksums (`eos/checksum.h`).

It is **not** protection against an attacker. Anyone can change a message and recompute its CRC;
use a MAC or a signature for that. It also detects errors only: it does not correct them.

## Quick start

```c
#include "eos/crc.h"

uint32_t crc = 0;
eos_crc_compute_table(&eos_crc_32_iso_hdlc, data, len, &crc);   /* one shot */

eos_crc_t c;                                                    /* incremental */
eos_crc_init_table(&c, &eos_crc_16_modbus);
eos_crc_update(&c, header, header_len);
eos_crc_update(&c, body, body_len);
eos_crc_final(&c, &crc);                  /* does not disturb c; reset() starts over */
```

Every call returns `eos_status_t`; check it in real code. Runnable: `examples/crc_frame_demo.c`
(catches a flipped bit) and `examples/crc_bench.c`.

## The parameters

A CRC treats the message as one long binary polynomial and keeps the remainder after dividing by
a fixed *generator* polynomial, with XOR as subtraction (no carries). Two ends agree on a CRC
only if they agree on all of these:

| Field | Meaning |
|---|---|
| `width` | bits in the result |
| `poly` | generator without its top `x^width` term, MSB-first: `0x1021` is x^16+x^12+x^5+1 |
| `init` | starting register. Non-zero makes leading zero bytes change the result |
| `refin` | process each byte least-significant bit first ("reflected") |
| `refout` | bit-reverse the final register |
| `xorout` | XORed onto the result. All-ones helps detect appended zero bytes |

**Reflected vs not.** A UART sends the least-significant bit first, so hardware on such a line
naturally shifts the register right and uses the bit-reversed polynomial (`0x8005` appears in code
as `0xA001`, `0x04C11DB7` as `0xEDB88320`). CAN sends MSB first and its CRC is not reflected.
In this API you always give `poly` and `init` MSB-first; the library does the reversing.

**The check value** is the CRC of the nine ASCII bytes `123456789`. Names are unreliable ("CRC-16"
or "CCITT" mean different algorithms in different documents), so compare the check value before
trusting any implementation. If it matches, all six parameters are very likely right.

| Preset (`eos_crc_...`) | width | poly | init | refin/out | xorout | check |
|---|---|---|---|---|---|---|
| `8_smbus` | 8 | 0x07 | 0x00 | no | 0 | 0xF4 |
| `8_maxim` (1-Wire) | 8 | 0x31 | 0x00 | yes | 0 | 0xA1 |
| `15_can` | 15 | 0x4599 | 0 | no | 0 | 0x059E |
| `16_ccitt_false` | 16 | 0x1021 | 0xFFFF | no | 0 | 0x29B1 |
| `16_xmodem` | 16 | 0x1021 | 0x0000 | no | 0 | 0x31C3 |
| `16_kermit` | 16 | 0x1021 | 0x0000 | yes | 0 | 0x2189 |
| `16_modbus` | 16 | 0x8005 | 0xFFFF | yes | 0 | 0x4B37 |
| `16_arc` | 16 | 0x8005 | 0x0000 | yes | 0 | 0xBB3D |
| `32_iso_hdlc` (Ethernet, zlib) | 32 | 0x04C11DB7 | 0xFFFFFFFF | yes | 0xFFFFFFFF | 0xCBF43926 |
| `32c` (Castagnoli) | 32 | 0x1EDC6F41 | 0xFFFFFFFF | yes | 0xFFFFFFFF | 0xE3069283 |

`32_iso_hdlc_nibble` is the same algorithm as `32_iso_hdlc` with a 16-entry table.

## How to pick

1. **Speaking an existing protocol:** use exactly what its specification says, including the byte
   order in which the CRC is stored. That order is not part of the CRC parameters and this library
   does not choose it for you. Modbus RTU sends the low byte first; XMODEM the high byte first.
2. **Designing your own:** wider is better against random corruption, which slips through an n-bit
   check with probability about 2^-n. For short frames CRC-16 is usually enough; for firmware
   images and files use CRC-32 or CRC-32C.
3. A good CRC catches all single-bit errors and all burst errors no longer than its width. How
   many *scattered* bit errors it is guaranteed to catch depends on the polynomial and the message
   length; Koopman's CRC polynomial tables are the usual reference.
4. Checksums (`sum8`, `xor8`, Fletcher, Internet) are much weaker: sum and XOR do not notice two
   swapped bytes. Use them when a protocol requires them (NMEA uses XOR, IP/UDP/TCP use RFC 1071).

## API summary

| Function | Purpose | Complexity | ISR-safe |
|---|---|---|---|
| `eos_crc_init` | bit-at-a-time context from parameters | O(width) | yes |
| `eos_crc_init_table` | table-driven context from a preset | O(width) | yes |
| `eos_crc_update` | feed bytes | O(len) | yes, time grows with len |
| `eos_crc_final` / `eos_crc_reset` | read result / start over | O(width) | yes |
| `eos_crc_compute`, `eos_crc_compute_table` | one-shot | O(len) | yes |
| `eos_crc_table_generate` | build a 256-entry table in RAM | O(256) | yes, but do it at start-up |
| `eos_crc_sum8`, `eos_crc_xor8`, `eos_crc_fletcher16`, `eos_crc_internet` | checksums, one-shot | O(len) | yes |

Errors: `EOS_ERR_ARG` (NULL, bad parameters), `EOS_ERR_STATE` (zeroed context),
`EOS_ERR_UNSUPPORTED` (table layout cannot serve those parameters).

## Design rationale

* **One context for both engines.** Start bitwise with any parameters; switch to a table by
  changing only the init call.
* **Tables are data attached to presets**, not selected by a `switch` on an enum, so the linker
  can discard those you never reference.
* **Const tables in flash** cost no RAM and no start-up code and cannot be corrupted by a stray
  pointer. The alternative is `eos_crc_table_generate()`:
  ```c
  static uint32_t ram[256];
  eos_crc_table_generate(&params, ram);
  const eos_crc_preset_t mine = {"mine", params, EOS_CRC_TABLE_U32, ram, 0};
  ```
  It always uses 32-bit entries (1 KiB of RAM) and rejects non-reflected widths below 8.
* **Parameters are MSB-first** as in published catalogues, so they can be copied from a datasheet.
* The tables were produced by a script; `tests/test_crc.c` recomputes every 256-entry table with
  the bitwise engine. The nibble table is covered by its results.
* Hardware CRC units (many STM32 parts have one) are not wrapped here; they are chip-specific.

## Memory and performance

RAM: `eos_crc_t` is 32 bytes (measured with `arm-none-eabi-nm` on a variable of that size). A
preset is 32 bytes plus its table, both read-only on the Cortex-M4 build.

| Table | Flash bytes |
|---|---|
| CRC-32 nibble | 64 |
| each CRC-8 table | 256 |
| each CRC-15/16 table | 512 (XMODEM and CCITT-FALSE share one; so do MODBUS and ARC) |
| each CRC-32 table | 1024 |

Code size for Cortex-M4, `.text` as reported by `arm-none-eabi-size`:

| Object | Bytes |
|---|---|
| `crc.o` | 1028 |
| `checksum.o` | 208 |
| `crc_presets.o` (all tables and presets) | 5159 |

```
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
    -Iinclude -I../common/include -c src/<file>.c -o <tmp>.o && arm-none-eabi-size <tmp>.o
```

To pay only for the tables you use, compile with `-fdata-sections` and link with
`-Wl,--gc-sections`. Naming a preset (even just `.params`) keeps its table; declare your own
`eos_crc_params_t` for a table-free build.

**Speed/size trade-off on the host** (Intel Xeon 2.10 GHz virtual machine, gcc 13.3, CMake
Release, CRC-32, `examples/crc_bench.c`, two runs):

| Engine | Table | MiB/s |
|---|---|---|
| bit-at-a-time | none | 92 - 112 |
| nibble | 64 B | 203 - 225 |
| byte | 1 KiB | 380 - 427 |

These say nothing about a microcontroller, where flash wait states and caches change the ratios.
Faster schemes (slicing-by-4/8, hardware instructions) are not implemented.

## Concurrency and interrupt safety

No global mutable state. Different contexts may be used concurrently, sharing const tables.
One context must have one user at a time: there is no locking. A RAM table must be fully
generated before anyone else reads it.

## Limitations

* Whole bytes only: CAN's CRC-15 covers a bit stream that need not end on a byte boundary, so
  `15_can` is for studying the algorithm and for byte-aligned data, not for building CAN frames.
* Widths up to 32; no CRC-64. The checksums have no incremental form.

## Verification

Run on Linux x86-64, 2026-12-23: `make test` (gcc 13.3), `make SAN=1 test`, `make CC=clang test`
(clang 18.1) and a `-DCMAKE_BUILD_TYPE=Release` build with both compilers: all passed
(12 tests). Cortex-M4 objects compile freestanding with no undefined symbols. **Not run on
hardware.** ThreadSanitizer not run (no threads).

The ten check values were reproduced by a separate long-division script in Python before being
written into the tests; CRC-32, CCITT-FALSE and XMODEM were also confirmed with Python's
`binascii.crc32` / `binascii.crc_hqx`. The tests repeat this with their own long-division model,
including 3000 random parameter sets.

## Related

Textbook: `tb-1-12-defensive-c-and-coding-standards`. Libraries: `../serialize/` (byte order for
storing the CRC), `../common/`. Reference: RFC 1071, "Computing the Internet Checksum"
(https://www.rfc-editor.org/rfc/rfc1071).

## Licence

MIT - see the repository `LICENSE`.
