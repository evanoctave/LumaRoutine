---
id: tb-4-04-gpio-lab
title: "GPIO lab — pin table, debouncer, one press one toggle"
type: lab
domain: embedded
tags: [gpio, debounce, register-mock, lab]
difficulty: 2
status: draft
prerequisites: [tb-4-03-memory-mapped-io-and-registers]
next: [tb-4-05-interrupts-and-exceptions]
verified: "host build with gcc 13.3 and clang 18.1 on Linux x86-64: tests fail on lab/ and pass on solutions/lab/; the real-board appendix was not built or run; nothing run on physical hardware"
updated: 2026-12-22
---

# Lab: pin table, debouncer, one press one toggle

Time: 2 to 3 hours. No hardware and no cross-compiler. Background: [the chapter](README.md),
sections 2, 6, 8 and 9.

## What you build

| Task | File you edit | Contract |
|---|---|---|
| A. Table-driven pin configuration | `lab/src/pins.c` | `lab/include/pins.h`, requirements R1–R9 |
| B. Timestamp button debouncer | `lab/src/button.c`, the contents of `button_t` in `lab/include/button.h` | requirements B1–B8 |
| C. One press, one LED toggle | `lab/src/app.c` | `lab/include/app.h`, requirements C1–C4 |

All register access goes through `mmio_read32()` and `mmio_write32()` (`lab/include/mmio.h`) with
real STM32F446 bus addresses. `lab/tests/mock_mmio.c` is a **model** of the RCC enable register
and the GPIO ports: it applies reset values, discards writes to unclocked ports, computes pad
levels and records the order of events. It is not silicon.

Do not edit the tests, the mock, or the public declarations. Derive addresses, offsets and field
layouts yourself from RM0390 or `third_party/cmsis/device-stm32f4/stm32f446xx.h`.

## Setup

```console
cd textbooks/04-embedded-systems/04-gpio/lab
make test
```

The skeleton compiles without warnings and the tests **fail**. Single tasks: `make test-pins`,
`make test-button`, `make test-app`. Also available: `make CC=clang` and `make SAN=1`; run
`make clean` when you switch.

## Task A requirements

- **R1** Validate the whole table before any register write. An empty table succeeds and writes
  nothing. A null table with a non-zero count, a port outside `'A'`–`'H'`, a pin above 15, an enum
  value out of range, or (in alternate mode only) an AF number above 15 gives `PINS_ERR_ARG`. The
  same port and pin twice gives `PINS_ERR_DUPLICATE`. On any error nothing is written.
- **R2** Enable the clocks of exactly the ports named in the table; keep all other enable bits.
- **R3** No access to a port before its clock is enabled.
- **R4** Only the fields of listed pins change, and old contents are replaced, whatever they were.
- **R5** Alternate-function pins get the right AF number, already in place when the pin enters
  alternate mode.
- **R6** A push-pull output starts at `initial_high` and is never driven to the other level, even
  briefly, whatever the latch held before.
- **R7** An open-drain output that starts released never drives the line, neither low nor high,
  even briefly.
- **R8** `pin_set` is a single write with no read. `pin_toggle` affects only its own pin. Neither
  writes `ODR`.
- **R9** `pin_get` returns the level of the pad.

## Task B requirements

Design first: draw the states and transitions on paper.

- **B1** After `button_init` the state is "released". A pin already active at that moment is
  debounced like any other press.
- **B2** A press is reported exactly once, by the first call at which the pin has read "pressed"
  at every call since a first such call at time $t_0$ and `now - t0 >= press_ms`.
- **B3** Any sample back at the old level cancels the candidate; timing starts afresh.
- **B4** A release follows the same rules with `release_ms`.
- **B5** Elapsed time decides, never the number of calls.
- **B6** Behaviour is unchanged when `now_ms` wraps from `0xFFFFFFFF` to 0.
- **B7** `active_low` selects which electrical level means "pressed".
- **B8** A time of 0 accepts the first differing sample.

Two `button_t` objects must be independent: no globals, no static or heap state.

## Task C requirements

Use only `pins.h` and `button.h`.

- **C1** `app_init` configures LD2 (PA5) as a push-pull output that starts off and is never driven
  high during initialisation, and B1 (PC13) as an input suited to the board's wiring: pressing
  connects the pin to ground, and the board provides the pull-up. No other port is clocked, and
  the debug pins keep their configuration.
- **C2** Each press toggles LD2 exactly once despite contact bounce of up to 8 ms; releasing
  toggles nothing. Confirmation time for both edges is 20 ms.
- **C3** An active pulse shorter than the confirmation time does nothing.
- **C4** Calling `app_init` again turns the LED off and restarts cleanly.

## Acceptance

1. `make test` ends with `LAB: ALL SUITES PASS`, with both compilers and with `SAN=1`.
2. You can explain, without looking, what goes wrong if the `MODER` write is moved to be the first
   write for each pin. Try it, predict which tests fail, then run them.
3. Introduce one deliberate bug of your own (for example, compare time with `>` against a deadline)
   and check whether the tests catch it. If not, write the test that does, in a separate file.

The reference solution and its reasoning are in `solutions/lab/`. Open it after your own passes.

## Troubleshooting

| Symptom in the output | Look at |
|---|---|
| unclocked access count is not 0 | order of clock enable and first port access; `pin_*` called for an unconfigured port |
| bad address count is not 0 | port base spacing, register offsets, the RCC address |
| `MODER` expected `0xA8000400`, differs in the top byte | you assigned the register instead of changing one field |
| a field value is off by a factor of four | shift computed with the pin number instead of `2 * pin` or `4 * (pin % 8)` |
| "ever driven" mask is non-zero | write order per pin |
| press reported one sample late or early | `<` against `<=` in the elapsed-time comparison |
| passes alone, fails for two buttons | state that lives outside `button_t` |

A `FAIL` line gives file and line; open the test, it is the specification. Under `gdb`, break on
`mmio_write32` to watch your writes in order.

## Extensions

- Add `pins_lock()` using the `LCKR` sequence, and extend a copy of the mock to model it.
- Add a long-press event (held for more than 800 ms) without breaking B1–B8; write its tests first.
- Debounce all 16 pins of a port at once with bitwise operations on the `IDR` value.

## Appendix: on the real NUCLEO-F446RE (not physically validated)

Nothing in this appendix has been built or run. Treat it as a plan to check, not a recipe.

1. Replace the mock with a target file that defines `mmio_read32` and `mmio_write32` as the
   volatile accesses shown in the comment of `mmio.h`. Your three source files should not change;
   if they must, that is a portability defect worth understanding.
2. Provide a millisecond counter from SysTick, and a startup file and linker script for the F446RE
   ([bare-metal programming](../02-bare-metal-programming-and-startup/README.md)). The QEMU kit's
   linker script describes a different part; do not flash it unchanged.
3. `main`: call `app_init()`, then call `app_poll(ms)` each time the millisecond counter changes.
4. Flash through the on-board ST-LINK, for example with OpenOCD's `board/st_nucleo_f4.cfg` or
   STM32CubeProgrammer.
5. Before powering anything external: 3.3 V logic only, no load on a pin beyond an LED with its
   resistor. LD2 and B1 are on the board and need no wiring.

Check against UM1724's schematic how B1 and LD2 are wired on your board revision. Then record what
you observed: does one press give one toggle? With a logic analyzer on PC13 (if the node is
accessible on your board), how long is the real bounce, and is 20 ms justified?
