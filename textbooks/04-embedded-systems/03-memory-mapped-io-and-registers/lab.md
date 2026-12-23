---
id: tb-4-03-memory-mapped-io-and-registers-lab
title: "Lab — Field helpers and a flag clear you can prove"
type: lab
domain: embedded
tags: [lab, mmio, registers, write-1-to-clear, host-testing]
difficulty: 3
prerequisites: [tb-4-03-memory-mapped-io-and-registers]
verified: "skeleton builds and FAILS make test (16 of 18 tests fail, and the must-not-compile check fails); reference solution in solutions/lab PASSES make test (18 tests) with gcc 13.3 and clang 18.1 on Linux x86-64, also with SAN=1 under gcc; not built on macOS; not run on a microcontroller"
updated: 2026-12-22
---

# Lab — Field helpers and a flag clear you can prove

**Time:** 2–3 hours. **Platform:** host (Linux or macOS), C11, no hardware.

You are handed the "reference manual" of a peripheral that does not exist, a register
simulator and an acceptance test suite. You write the register header, a small set of field
and flag helpers, and four operations on the peripheral. The tests check final register values
*and* bus traffic: how many reads and writes you performed and what you wrote.

The peripheral is invented on purpose. No vendor header defines it, so you have to transcribe
it from the description, which is the skill being practised.

## Setup

```sh
cd textbooks/04-embedded-systems/03-memory-mapped-io-and-registers/lab
make test
```

The skeleton builds without warnings and fails. Edit only `evc_regs.h`, `regfield.h` and
`evc.c`. Do not look in `../solutions/` until you pass or have been stuck for a long time.

## Manual extract: EVC, event capture unit (invented)

All registers are 32 bits wide, word access only. All reset values are `0x0000 0000`. Reserved
bits must be written as 0 unless the table says otherwise. The register block occupies `0x18`
bytes. Offsets not listed are reserved.

### Register access types

| Type | Meaning |
|---|---|
| `rw` | read and write |
| `r` | read-only; writes have no effect |
| `rc_w1` | read; writing 1 clears, writing 0 has no effect; set by hardware |
| `rc_w0` | read; writing 0 clears, writing 1 has no effect; set by hardware |

### EVC_CTRL — control register, offset 0x00

| Bits | Field | Type | Meaning |
|---|---|---|---|
| 0 | `EN` | rw | 1 enables capture |
| 7:4 | `PRESC` | rw | prescaler, 0 to 15 |
| 9:8 | `EDGE` | rw | 0 rising, 1 falling, 2 both, **3 reserved: must not be written** |
| 23:16 | `FILT` | rw | input filter length, 0 to 255 |

### EVC_STAT — status register, offset 0x04

| Bits | Field | Type | Meaning |
|---|---|---|---|
| 0 | `CAPF` | rc_w1 | a value was captured |
| 1 | `OVRF` | rc_w1 | a capture was overwritten before it was read |
| 2 | `ERRF` | rc_w1 | input error |
| 3 | `TIMF` | rc_w1 | capture timeout |
| 8 | `BUSY` | r | capture in progress (not an event) |

### EVC_IEN — interrupt enable register, offset 0x08

Bits 3:0 (`rw`) enable the interrupt of the corresponding `EVC_STAT` flag.

### EVC_CAPT — capture register, offset 0x10

Bits 31:0 (`r`): the captured counter value.

### EVC_LINK — link status register, offset 0x14

| Bits | Field | Type | Meaning |
|---|---|---|---|
| 0 | `SYNCF` | rc_w0 | synchronisation gained |
| 1 | `LOSSF` | rc_w0 | synchronisation lost |
| 2 | `FRMF` | rc_w0 | framing fault |

## Tasks

### Task 1 — transcribe the register map (`evc_regs.h`)

Requirements:

- Every register is at the offset the manual gives and the struct has the stated size.
- Every `_Pos` and `_Msk` name in the file has the value the bit tables give.
- A register the manual marks read-only cannot be assigned to by driver code: the compiler
  must reject it.
- Recommended: make the compiler check the offsets on every build.

### Task 2 — field and flag helpers (`regfield.h`)

The contract of each function is in its comment. In summary:

- A field is described by its mask alone (contiguous ones). Derive the position from the mask.
  No path may shift by 32 or more; a mask of 0 is handled.
- `reg_field_write` rejects a value that does not fit without touching the bus; otherwise one
  read and one write.
- The two flag-clear helpers perform exactly one write and no read, cannot clear a flag the
  caller did not name, and write reserved bits as 0.

### Task 3 — the four operations (`evc.c`)

Implement the functions documented in `evc.h`. No addresses appear in this file, and every
register access goes through `bus.h` (directly or through your helpers). Pay attention to the
second half of the contract of `evc_take_events`: an event raised by hardware *after* your
read must still be pending when you return.

## Acceptance criteria and self-check

```sh
make test              # 18 tests, plus a file that must NOT compile; ends with LAB PASSED
make clean && make test CC=clang
make clean && make test SAN=1
```

All three must end with `LAB PASSED` and no warnings. Test names start with `t1_`, `t2_` or
`t3_` to show which task they check. Before you stop, answer in writing:

1. Why does `evc_take_events` not simply write `EVC_STAT_EVENTS_Msk`?
2. Which of your functions would be unsafe if both the main loop and an interrupt handler
   called them on the same block, and why are the flag clears not among them?
3. What would have to be true of the real hardware for these tests to mislead you?

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| `offsetof` checks fail from one register onward | the manual has a gap that your struct lacks |
| the must-not-compile check fails | the read-only member is missing a qualifier |
| a `field_*` test fails only for `0x80000000` or `0xFFFFFFFF` | a signed type, or a shift count of 32 |
| UBSan reports division by zero or a bad shift | the mask-0 case |
| a clear test reports 1 read where 0 are expected | you used a read-modify-write helper on flags |
| `-Wconversion` errors | mix only `uint32_t` operands; give constants a `u` suffix |
| `utest.h not found` | run from inside the repository, or pass `UTEST=<directory>` |

## Extensions

- Add `reg_field_write_checked()`, a macro that rejects an out-of-range *constant* at compile
  time and still works for variables through the run-time path.
- Compile `regfield.h` for the Cortex-M4 (`arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -O2 -S`)
  and check what `field_get` with a constant mask costs compared with a hand-written shift.
- Make `bus.h` without `BUS_SIM` compile for the target and compare the code of
  `evc_link_ack` with what you would write by hand.

### On the real NUCLEO-F446RE (optional, not physically validated)

No step here has been tried on a board. With a debugger attached, halt before and after your
own code sets `RCC_APB1ENR.USART2EN`, and compare the values the debugger shows for
`USART2->SR` (address `0x40004400`) and for `BRR` after writing it. Write down what you
predict first: chapter sections 7 and the warning about debugger reads in "Common mistakes"
both apply. Connect nothing to the pins for this experiment.
