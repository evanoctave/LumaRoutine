---
id: tb-4-01-microcontroller-architecture-solutions
title: "Microcontroller architecture — worked solutions"
type: doc
domain: embedded
tags: [microcontroller, memory-map, clock-tree, solutions]
updated: 2026-12-22
---

# 4.01 — Worked solutions

The code for exercises 6, 7 and 11 is in this directory: `reset_cause.c`, `bitband.c`,
`pll_solver.c`, with tests in `test_solutions.c`. `make test` runs them; to try your own
version, put your function in place of the matching file in a copy of this directory.

## Exercise 1

1. **Microcontroller.** Two years on batteries requires microamp sleep and instant wake, and
   the job is a sensor, a display and a relay. Software: one image in on-chip flash, running
   from reset in microseconds, mostly asleep.
2. **Application processor.** Video encoding, a file system and a web server need hundreds of
   megabytes of RAM, a camera interface and an OS with an MMU. Software: boot ROM, boot
   loader, Linux kernel, root file system, then your processes; boot takes seconds.
3. **Wireless SoC.** The radio and its protocol stack decide it. Software: vendor SDK with an
   RTOS, application in external flash executed through a cache, second-stage boot loader.
4. **FPGA.** Forty inputs observed *simultaneously* at 10 ns cannot be serviced by one core: an
   interrupt alone costs more than 10 ns. There is no software in the capture path; you
   describe 40 capture circuits and a timestamp counter, perhaps with a small processor beside
   them to move the results.

## Exercise 2

| Address | Region | What | Bus | Enable |
|---|---|---|---|---|
| `0x08004000` | Code | main flash, offset 16 KiB (the start of sector 1 if the first sectors are 16 KiB) | flash interface | none |
| `0x2001C010` | SRAM | SRAM2 + `0x10` (SRAM2 starts at `0x2001C000`) | AHB matrix | none needed at reset |
| `0x40013800` | Peripheral | SYSCFG, first register (`MEMRMP`) | APB2 | `RCC->APB2ENR` bit 14 |
| `0x40020C14` | Peripheral | `GPIOD->ODR` (GPIOD at `0x40020C00`, ODR offset `0x14`) | AHB1 | `RCC->AHB1ENR` bit 3 |
| `0x42000000` | Peripheral (bit-band alias) | bit 0 of the word at `0x40000000`, i.e. `TIM2->CR1` bit 0 (`CEN`) | APB1 | `RCC->APB1ENR` bit 0, because the access lands in TIM2 |
| `0xE000E100` | Private peripheral bus | `NVIC->ISER[0]` | PPB | none |
| `0x00000010` | Code (boot alias) | same cell as `0x08000010` | flash | none |

The word at offset `0x10` is entry 4 of the vector table. Entries are: 0 initial stack pointer,
1 reset, 2 NMI, 3 HardFault, 4 **MemManage fault**. The core treats it as the handler address.

`addr2region` only says that `0x42000000` is in the peripheral bit-band alias; turning an alias
address back into register and bit is the inverse of exercise 7: `byte_offset = (A - 0x42000000) / 32`, `bit = ((A - 0x42000000) % 32) / 4`.

## Exercise 3

1. VCO input $16/16 = 1$ MHz, VCO output $1 \times 336 = 336$ MHz.
   SYSCLK $= 336/4 = 84$ MHz, HCLK = 84 MHz, PCLK1 = 42 MHz, PCLK2 = 84 MHz. APB1 is divided,
   so its timers get $2 \times 42 = 84$ MHz; APB2 is not divided, so its timers get 84 MHz.
   48 MHz domain: $336/7 = 48$ MHz exactly.
2. One wait state per started 30 MHz beyond the first: $\lceil 84/30 \rceil - 1 = 2$. They are
   written to `FLASH->ACR` **before** switching `SW` to the PLL (and before anything else that
   raises HCLK).
3. USART2 is on APB1: $42\,000\,000 / 139 \approx 302\,158$ baud, 2.62 times too fast.

## Exercise 4

1. (a) `PORRSTF`, `BORRSTF` and `PINRSTF`. A power-on sets the brown-out flag too, and the
   internal reset drives NRST. (b) `PORRSTF`, `BORRSTF`, `PINRSTF`, `IWDGRSTF`: flags
   accumulate. (c) the same four: the button only sets `PINRSTF`, which was already set.
2. (b) `IWDGRSTF` and `PINRSTF`. (c) `PINRSTF` alone.

The point: without clearing, the register describes history since the last power cycle, not the
last reset, and (c) is indistinguishable from (b).

The flag behaviour is that described in RM0390 for `RCC_CSR`; it has not been observed on
hardware here.

## Exercise 5

- **Line 1** writes `APB1ENR` with a bit mask that belongs to `AHB1ENR`. The value is bit 0,
  which in `APB1ENR` is `TIM2EN`. GPIOA never gets a clock, so lines 3 and 4 are lost on the
  chip as far as the LED is concerned. It also uses `=`, which clears every other APB1 enable.
- **Line 2** sets bit 17 of `APB2ENR`, which is `TIM10EN`, not USART2. USART2 stays frozen.
- **Line 3** assigns the whole register. It clears the mode fields of PA13, PA14 and PA15, which
  reset to alternate function for the debug port. It also leaves PA2 and PA3 as inputs, so the
  UART could never reach the pins. Note the inconsistency to think about: if GPIOA's clock were
  really off, this write would not take effect on the chip. It becomes destructive as soon as
  line 1 is corrected (or if some earlier code had enabled the clock). The lost debug
  connection is therefore explained by line 3 *with the clock on*; in a report that shows lost
  debug access, check which build was actually flashed.

Corrected:

```c
RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
(void)RCC->APB1ENR;                      /* let the enable take effect */

uint32_t m = GPIOA->MODER;
m &= ~((3u << 4) | (3u << 6) | (3u << 10));     /* PA2, PA3, PA5 only */
m |=   (2u << 4) | (2u << 6) | (1u << 10);      /* AF, AF, output     */
GPIOA->MODER = m;

uint32_t a = GPIOA->AFR[0];
a &= ~((0xFu << 8) | (0xFu << 12));
a |=   (7u << 8)   | (7u << 12);                /* AF7 = USART2       */
GPIOA->AFR[0] = a;

GPIOA->BSRR = (1u << 5);                        /* set PA5 atomically */
```

The AF7 assignment comes from the datasheet's alternate-function table (the chapter quotes it
from memory; confirm it). Recovery: connect under reset, or pull BOOT0 high so the system
memory runs instead of the faulty firmware, then connect and erase the flash.

## Exercise 6

See `reset_cause.c`. The order is: low-power, window watchdog, independent watchdog, software,
power-on, brown-out, pin. `PINRSTF` accompanies every internal source, so it must be tested
last; `BORRSTF` accompanies a power-on, so power-on must be tested before brown-out. The
relative order of the first four hardly matters when flags were cleared beforehand, because
only one of them can be the cause of one reset. Real firmware should also log the raw register
value: the string throws information away.

## Exercise 7

1. Each byte of the bit-band region occupies 8 words = 32 bytes of alias space, and each bit
   one word = 4 bytes:
   $$\text{alias} = \text{base} + \mathtt{0x02000000} + 32\,(A - \text{base}) + 4b$$
2. `SRAM2_BASE` is `0x2001C000`, offset `0x1C000` = 114 688 bytes. Times 32 is `0x380000`, so
   the alias is `0x22380000`, which is `SRAM2_BB_BASE`.
3. See `bitband.c`. The range check is on the byte that holds the bit, `addr - base + bit/8`,
   not on `addr` alone: bit 8 of the last byte would fall outside the region.
4. `REG |= mask` is a load, an OR and a store. An interrupt between load and store that changes
   another bit has its change overwritten by the stale value. A store to the alias word is one
   instruction on the core's side, and the bus interface performs the read-modify-write as a
   locked sequence that an exception cannot split. This does not make it safe for every
   register: the hidden access still reads and writes the whole register, so status registers
   with write-1-to-clear bits need their own method.

## Exercise 8

1. P5 is reserved for the LED, so `SPI_SCK` has only **P4**. Now count: 10 signals, 10 usable
   pins (P0–P4, P6–P10), so every pin must be used; keep checking that no pin is left with no
   possible signal. One valid answer:

   | Signal | Pin |
   |---|---|
   | ADC, ADC | P0, P1 |
   | UART_TX, UART_RX | P2, P3 |
   | SPI_SCK, MISO, MOSI | P4, P8, P9 |
   | I2C_SCL, SDA | P6, P7 |
   | PWM | P10 |

   There are exactly six valid assignments (checked by exhaustive search while this solution
   was written). A good method is to take, at each step, the signal or pin with the fewest
   remaining choices.
2. Not with the LED kept: there are 11 signals and 10 usable pins, so by counting no
   assignment exists. The options are to drop a signal, add an external device (an I2C or SPI
   PWM driver or ADC), choose a larger package, or give up the on-chip LED pin. Checking the
   last option rather than assuming it:
   losing the LED frees P5 and makes 11 signals on 11 pins, which does have a solution, for
   example P0=TX, P1=ADC, P2=PWM, P3=RX, P4=SCK, P5=ADC, P6=SCL, P7=SDA, P8=MISO, P9=MOSI, P10=PWM.
3. Check the real datasheet's pin and alternate-function tables for the exact package; check
   the board manual and errata; verify electrical constraints (5 V tolerance, pins with limited
   drive such as RTC-domain pins, boot and debug pins); run the vendor pin planner; keep SWD
   free; record the table in the repository and have someone else review it.

## Exercise 9

1. $V = L\,\Delta i/\Delta t = 20\times10^{-9} \times 0.030 / (2\times10^{-9}) = 0.3$ V.
2. One count is $3.3/4096 = 0.806$ mV, so 20 mV is about 25 counts, nearly five bits lost.
3. Duty cycle $5/2000 = 0.0025$.
   $I = 0.0025 \times 12\,000 + 0.9975 \times 3 = 30 + 2.99 \approx 33\ \mu$A, so
   $220\,000/33 \approx 6\,670$ h, about 278 days. With 300 µA sleep:
   $I = 30 + 299 = 329\ \mu$A, about 670 h or 28 days.
   In the first design the active part is 30 of 33 µA. Halving the wake time gives about 18 µA
   (some 509 days); halving the sleep current gives 31.5 µA (291 days). Work on the wake time.
   All of this ignores regulator losses, self-discharge and cell voltage under pulse load.

## Exercise 10

`PLLCFGR = 0x27405A08`: `PLLM` = 8, `PLLN` = 360, `PLLP` field 0 (divide by 2), `PLLSRC` = 1
(HSE), `PLLQ` = 7, `PLLR` = 2. `CFGR = 0x0000100A`: `SW` = 2 and `SWS` = 2 (main PLL P output),
`HPRE` = 0 (divide by 1), `PPRE1` = `100` (divide by 2), `PPRE2` = 0 (divide by 1).
`DCKCFGR = 0`: `TIMPRE` = 0.

VCO input 1 MHz, VCO output 360 MHz, SYSCLK = HCLK = 180 MHz, PCLK1 = **90 MHz**, PCLK2 =
**180 MHz**, APB1 timers 180 MHz, APB2 timers 180 MHz, VCO/Q = **51.43 MHz**.

Violations: PCLK1 is twice its 45 MHz limit; PCLK2 is twice its 90 MHz limit; the USB clock is
not 48 MHz. Over-clocked peripheral buses explain erratic behaviour.

Corrections: `PPRE1` = divide by 4 (`101`), `PPRE2` = divide by 2 (`100`), giving
`CFGR = 0x0000940A`. Prefer a 2 MHz VCO input (`PLLM` = 4, `PLLN` = 180). For USB either run
at 168 MHz (`PLLN` = 168, `PLLQ` = 7 with `PLLM` = 4), or keep 180 MHz and take 48 MHz from
PLLSAI.

Outside the dividers, 180 MHz needs: 5 flash wait states set before the switch; the PWR clock
enabled, the regulator at the highest voltage scale, and over-drive enabled and switched
(`PWR->CR` `ODEN` then `ODSWEN`, waiting for `ODRDY` and `ODSWRDY`); HSE started in the right
mode (bypass on the Nucleo) with a timeout; and every baud rate and timer divider recomputed.
The exact ordering rules are in RM0390, "Power controller" (from memory, unverified here).

## Exercise 11

See `pll_solver.c`. The space is small (62 × 383 × 4), so exhaustive search is correct by
inspection and fast enough. The details that matter: compare `src_hz` against
`1 MHz × M` and `2 MHz × M` rather than dividing first; compute `src_hz × N` in 64 bits;
require the division by `M` to be exact. 8 MHz to 180 MHz gives M=4, N=180, P=2; with USB it
is impossible, because 360 MHz is not a multiple of 48 MHz and no other VCO frequency in range
yields 180 MHz with an even P.

## Exercise 12

Data rate: $8\,000 \times 16 = 128\,000$ B/s. A 250 ms stall accumulates
$128\,000 \times 0.25 = 32\,000$ bytes. With margin for two stalls close together and
double-buffering, plan for at least 64 KiB of logging buffer, plus stacks, CAN queues and the
file system (say 20 KiB). Flash: 180 KiB per image × 2 images = 360 KiB plus a boot loader.

- **A** fails three ways: one CAN controller, 32 KiB RAM (not even one stall), 256 KiB flash
  for two 180 KiB images. Its excellent stop current does not rescue it.
- **C** meets the data needs with huge margin, but BGA violates the hand-rework requirement,
  and the cost and stop current are worse.
- **B** fits: two CAN, 128 KiB RAM against about 85 KiB needed, 512 KiB flash against about
  390 KiB, four-bit SD, reworkable package.

B's risks are the things to prototype. First: sustained logging with the real SD cards and file
system while measuring the longest write stall and the buffer high-water mark; stalls much
beyond 250 ms, or a high-water mark near the RAM available, would force external RAM or a
different part. Second: the off-state budget. 100 µA for the MCU is small beside a typical CAN
transceiver and regulator, but it must be checked against the vehicle requirement, which the
problem did not quantify: ask for the number. Also check flash margin (about 120 KiB left for
five years of features), pin routing for both CAN, SD and analog together, and the vendor's
longevity commitment.
