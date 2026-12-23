---
id: tb-4-01-microcontroller-architecture-lab
title: "Lab 4.01 — Facts from primary sources, and a clock-tree decoder"
type: lab
domain: embedded
tags: [clock-tree, rcc, memory-map, cmsis, lab]
difficulty: 2
status: draft
prerequisites: [tb-4-01-microcontroller-architecture]
next: []
verified: "starter and reference solution built and run with gcc 13.3 on Linux x86-64: make test fails on the starter and passes with solutions/lab; not built on macOS; nothing run on hardware"
updated: 2026-12-22
---

# Lab 4.01 — Facts from primary sources, and a clock-tree decoder

Time: about two hours. Hardware: none. You need a C11 compiler, `make`, `grep`, and ideally
PDFs of RM0390, DS10693 and UM1724 saved where you can read them offline.

## Objectives

- Extract addresses, bit positions and interrupt numbers from the CMSIS headers instead of from
  memory or a web search.
- Turn the clock-tree diagram into code: register values in, frequencies out.
- Encode the device limits so that an illegal configuration is detected before it reaches a
  board.

## Setup

```sh
cd textbooks/04-embedded-systems/01-microcontroller-architecture/lab
make test          # builds, then FAILS: that is the starting state
```

You edit two files only: `facts.h` and `clocktree.c`. `clocktree.h` is the specification; read
it completely first. Do not open `../solutions/` until you are finished.

## Part A — fourteen facts (about 30 minutes)

Replace every `LAB_TODO` in `facts.h`. The test checks each value against a digest, so it tells
you which fact is wrong without telling you the answer.

Rules that make this worth doing:

1. Next to each value, write a comment naming where you found it: header macro, or document and
   section.
2. Derive addresses the way the header does (bus base + offset), and get register offsets from
   the `_TypeDef` structs.
3. Do not copy a value from the chapter text without then finding it in the header.

## Part B — the clock tree (about 75 minutes)

**B0. Check the limits.** `clocktree.h` states seven limits from the author's knowledge of
RM0390 and DS10693. Find each in your copy of the documents and write down the section. If one
disagrees, record it. If you have no PDFs yet, note that the limits remain unconfirmed.

**B1–B4.** Implement the five functions. Field positions come from the header
(`RCC_PLLCFGR_*`, `RCC_CFGR_*`, `RCC_DCKCFGR_TIMPRE`). Requirements:

- `clk_decode`
  - Errors are checked in the order of `clk_status_t`, and `*out` is untouched on error.
  - HSE is "needed" if it is the PLL source or the current system clock.
  - A zero `PLLM`, `PLLQ` or `PLLR` field is an error even if the PLL is not in use.
  - PLL frequencies are computed even when the PLL is not the system clock.
  - The `PLLP` field values 0, 1, 2, 3 mean divide by 2, 4, 6, 8.
  - `SYSCLK` follows the *status* field `SWS`, including the PLL R output.
  - `vco_out` is `source * PLLN / PLLM` with no overflow and no early division. All final
    results truncate to whole hertz.
  - Timer clocks: with `TIMPRE` = 0, an APB prescaler of 1 gives PCLK, otherwise 2 × PCLK.
    With `TIMPRE` = 1, prescalers 1, 2 and 4 give HCLK, otherwise 4 × PCLK.
- `clk_check_limits`: every limit is inclusive (equal to the limit is legal).
- `clk_flash_latency`, `clk_bus_clock`, `clk_timer_clock`: exactly as documented in the header.
- No dynamic allocation and no floating point: this code could run on the target.

**B5. Use it.** Run `make run`, then decode the dump of exercise 10 with
`./build/clockreport 0x27405A08 0x100A 0 8000000` and compare with your hand calculation.

## Acceptance criteria

- `make test` prints `LAB PASS`.
- `make CC=clang test` and `make SAN=1 test` also pass (run `make clean` between them; skip
  clang if it is not installed, and say so in your notes).
- No compiler warnings (the Makefile uses `-Werror`).
- You can explain, without looking: why `vco_out` needs 64-bit arithmetic, why `SWS` and not
  `SW`, and why the timer clock can exceed the bus clock.

## Self-check

```sh
make clean && make test && make run
```

Then add one test of your own to a copy of `test_clocktree.c` for a configuration from your
B0 reading, predict the result on paper first, and run it.

## Troubleshooting

| Symptom | Look at |
|---|---|
| A fact is "wrong" although the header agrees | Base address versus register address; bit number versus bit mask; IRQ number versus vector-table position |
| 180 MHz comes out as a small number | The multiplication overflowed 32 bits |
| Result is off by a few kilohertz for odd dividers | You divided before multiplying |
| AHB results wrong only for large prescalers | The `HPRE` encoding is not a plain power-of-two sequence; read the header's `RCC_CFGR_HPRE_DIVx` values |
| Sanitizer reports a shift or index error | A field was not masked before being used |
| Every test fails after one edit | `make clean`, rebuild, and read the first compiler message |

## Extensions

1. Add `clk_usart_brr(pclk, baud)` with a stated error tolerance, and tests at the limits.
2. Add the inverse of `clk_bus_clock`: given an address, the enable register and bit, for the
   ten peripherals you expect to use first. Verify each against the header.
3. Write a second checker for a different part (the STM32F405 header is vendored too) and list
   which assumptions of your code break.

## On the real NUCLEO-F446RE (optional, not physically validated)

Nothing in this section has been run. With a board, halt it immediately after reset with your
debug tool, read `RCC->PLLCFGR` (`0x40023804`), `RCC->CFGR` (`0x40023808`) and `RCC->DCKCFGR`
(`0x4002388C`), and pass the values to `clockreport` with HSE 8000000. Before trusting any
difference, check the addresses against the header and the reset values against RM0390.
Connect only over the board's own USB port and do not wire anything to the pins for this lab.

## When you are done

Compare with `../solutions/lab/` (`make test` there builds the same tests against the
reference). Note one thing the reference does differently and decide which you prefer.
