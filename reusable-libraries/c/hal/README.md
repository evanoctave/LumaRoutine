---
id: lib-c-hal
title: eos_hal - hardware abstraction interfaces and host mocks
type: doc
domain: c
tags: [library, hal, drivers, mocking, embedded, testing]
verified: "make test, make SAN=1 test, make CC=clang test and make CC=clang SAN=1 test passed on Linux x86-64 (gcc 13.3, clang 18.1) on 2026-12-23; headers and example driver compiled for Cortex-M4; not run on hardware"
updated: 2026-12-23
---

# eos_hal - write and test drivers with no hardware

## What it is / is not

Eight small C interfaces (GPIO, UART, SPI, I2C, CAN, ADC, PWM, clock), each a table of function
pointers plus a context pointer, and a scriptable host-side fake of each one. Code written against
the interfaces can be unit-tested on your laptop, including the failures that are hard to cause on
a bench: a NACK in the middle of a write, a stuck bus, a UART overrun, a CAN controller going
bus-off.

Two CMake targets: `eos_hal` (headers only) and `eos_hal_mock` (the fakes, for host tests).

**It is not** an implementation for any microcontroller. No register is touched anywhere here.
Writing the STM32 implementation is your own portfolio project; these headers are one possible
target shape for it. Disagree with them where your reference manual gives you a reason.

## Quick start

```c
#include "eos/hal/mock/i2c.h"

static eos_hal_mock_i2c_t wire;
static eos_hal_mock_i2c_dev_t chip;

eos_hal_mock_i2c_init(&wire);                 /* check every status in real code */
eos_hal_mock_i2c_dev_init(&chip, 0x48);
eos_hal_mock_i2c_attach(&wire, &chip);
chip.regs[0x00] = 0x7E;                       /* what the "ID register" holds */

eos_hal_i2c_t bus = eos_hal_mock_i2c_iface(&wire);   /* all your driver ever sees */
uint8_t reg = 0x00, id = 0;
eos_status_t st = eos_hal_i2c_write_read(&bus, 0x48, &reg, 1, &id, 1);   /* EOS_OK, 0x7E */

eos_hal_mock_i2c_set_stuck(&wire, true);
st = eos_hal_i2c_write_read(&bus, 0x48, &reg, 1, &id, 1);   /* EOS_HAL_I2C_ERR_TIMEOUT */
```

A complete driver for a **made-up** temperature sensor (`EDU-T1`, no such part exists) is in
`examples/edu_t1.[ch]`, with its demo `examples/edu_t1_demo.c` and tests `tests/test_edu_t1.c`.
The driver includes only `eos/hal/i2c.h`.

```
make test && ./build/edu_t1_demo
```

To use it from another library: `eos_require(hal)`, then link `eos_hal` (firmware-safe code) or
`eos_hal_mock` (tests).

## API summary

Call the `static inline` wrappers, not the function pointers. A wrapper returns `EOS_ERR_ARG` for
a NULL handle or an invalid argument and `EOS_ERR_UNSUPPORTED` for an operation the
implementation left NULL, so an implementation can assume well-formed arguments. "ISR" says what
an implementation must permit.

| Interface (`eos/hal/`) | Operations (`eos_hal_<name>_...`) | Blocks? | ISR-safe? |
|---|---|---|---|
| `gpio.h` | configure, write, read, toggle | no | write/read/toggle yes; configure no |
| `uart.h` | configure, write, write_byte, read_byte, set_handler, set_events, take_errors | no | write, read, set_events, take_errors yes |
| `spi.h` | configure, transfer (full duplex) | yes, O(len) | no |
| `i2c.h` | write, read, write_read (repeated start) | yes, O(len) | no |
| `can.h` | configure, send, receive, set_filter | no | send yes; the rest no |
| `adc.h` | read_raw, resolution_bits, reference_mv, to_mv | one conversion | one context per converter; to_mv yes |
| `pwm.h` | set_frequency, set_duty | no | set_duty only |
| `clock.h` | millis, micros, delay_ms, delay_us, elapsed | delays only | millis, micros, elapsed yes |

I2C failures are distinct (aliases of `eos/status.h` codes):

| Name | Code | Meaning |
|---|---|---|
| `EOS_HAL_I2C_ERR_ADDR_NACK` | `EOS_ERR_NOT_FOUND` | nobody answered the address |
| `EOS_HAL_I2C_ERR_DATA_NACK` | `EOS_ERR_CLOSED` | the device refused a byte |
| `EOS_HAL_I2C_ERR_BUS` | `EOS_ERR_IO` | bus protocol error or lost arbitration |
| `EOS_HAL_I2C_ERR_TIMEOUT` | `EOS_ERR_TIMEOUT` | bus stuck |

### Mocks (`eos/hal/mock/`)

| Mock | What a test can do |
|---|---|
| `gpio` | drive or release pins, script successive input values, read the level change log |
| `uart` | inject RX bytes and errors, inspect TX, loopback, limit TX space, deliver interrupts with `run_irqs` |
| `spi` | script MISO bytes or plug in a byte-level device callback, inspect each transfer, inject a fault |
| `i2c` | several 256-register devices on one bus, NACK after N bytes, stuck bus, one-shot faults, transaction log |
| `can` | several nodes on a virtual wire, identifier arbitration, filters, bus-off, RX overrun; `step`/`run` move frames |
| `adc` | per-channel sample sequences (hold last or repeat), one-shot fault |
| `pwm` | current frequency and duty per channel plus a call log |
| `clock` | advance fake time; delays advance it and return at once; optional auto-advance per read |

A full recording buffer never changes what the code under test sees: the mock counts what it
dropped (`log_dropped`, `records_dropped`, `tx_dropped`).

## Design rationale

* **Function table + context** instead of link-time substitution (one `uart_write` symbol replaced
  at link time): a program can hold two buses or a real and a fake one at once, and tests need no
  build tricks. The price is an indirect call that the compiler usually cannot inline.
* **Validation in the wrappers**, so every implementation, fake or real, rejects the same inputs.
* **Status return plus out-parameter** everywhere, including the clock, so no failure is silent.
* **SPI has no chip select**: it is a GPIO, and one selection often spans several transfers.
* **`write_read` is its own operation** because a STOP between the two halves releases the bus.
* **Explicit delivery** of CAN frames and UART interrupts (the test says when) keeps tests
  deterministic. A mock with threads or timers would be more lifelike and flaky.
* **PWM duty in hundredths of a percent** avoids floating point in firmware.
* **No callbacks or DMA for SPI/I2C.** Asynchronous transfers are a different, larger contract.

## Memory and performance

A handle is two pointers (16 bytes on the x86-64 host). The headers alone generate no code; the
wrappers cost whatever is inlined at each call site.

Cortex-M4, measured with `arm-none-eabi-size` (GCC 13.2.1); `text` bytes, data and bss 0:

```
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
  -Iinclude -I../common/include -Iexamples -c examples/edu_t1.c -o edu.o && arm-none-eabi-size edu.o
```

* `examples/edu_t1.c` with its inlined I2C wrappers: **306** bytes.
* A file including all eight interface headers and calling nothing: **0** bytes.

The mocks are meant for the host. They also compiled with the same flags (188 to 856 bytes of
`text` each), and on the host (`gcc -Os`, `size`) their `text` is 356 to 1333 bytes each.

Mock instance sizes on x86-64 (`sizeof`), for stack-size judgement: gpio 2064, uart 408, spi 1872,
i2c bus 1136 + 280 per device, can bus 80 + 472 per node, adc 536, pwm 856, clock 16 bytes.
Prefer `static` instances in tests. No allocation anywhere.

## Concurrency and interrupt safety

The interface headers state what a real implementation must guarantee (table above). **The mocks
are not thread safe** and do not simulate preemption: UART handlers run on the calling thread when
you call `run_irqs`. A test that passes here says nothing about race conditions in your interrupt
code.

## Limitations

* The mocks model the contracts, not electricity or timing: no baud-rate or bit-rate delays, no
  GPIO contention, a floating input reads low, no SPI mode or bit-order effect on data.
* The CAN mock has no error frames or error counters; nodes at different bit rates simply do not
  hear each other. A lone node keeps its frames pending, as an unacknowledged transmitter would.
* No I2C clock-rate setting (leave it to the implementation's init), 10-bit addresses, SPI slave
  mode, CAN FD, CAN error-state query, ADC scan/DMA or timer input capture.
* Fixed capacities: the `EOS_HAL_MOCK_*` macros in each mock header.
* The interfaces have never been implemented for real hardware, so expect to revise them once you
  try.

## Verification

Run on Linux x86-64, gcc 13.3.0 and clang 18.1.3, 2026-12-23:

| Command | Result |
|---|---|
| `make test` | 3/3 test programs passed (21 tests in total) |
| `make SAN=1 test` | passed under ASan + UBSan |
| `make CC=clang test` | passed |
| `make CC=clang SAN=1 test` | passed |
| `./build/edu_t1_demo` | 23.500 C, then `EOS_ERR_TIMEOUT` with the bus stuck |
| Cortex-M4 compile (above) | no warnings |
| each public header alone, `gcc -std=c11` and `g++ -std=c++20`, `-fsyntax-only` | no warnings |

`make TSAN=1 test` was not run: the library creates no threads. macOS and arm64 hosts were not
tried. Not run on hardware.

## Related

`../common/` (status codes). The unit-test framework is `../test-framework/utest.h`.

## Licence

MIT - see the repository `LICENSE`.
