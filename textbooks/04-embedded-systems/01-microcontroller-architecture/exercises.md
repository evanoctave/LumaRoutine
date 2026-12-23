---
id: tb-4-01-microcontroller-architecture-exercises
title: "Microcontroller architecture — exercises"
type: doc
domain: embedded
tags: [microcontroller, memory-map, clock-tree, exercises]
updated: 2026-12-22
---

# 4.01 — Exercises

Attempt each one on paper or in your own files before opening `solutions/`. One star is recall
and direct application, four stars needs design work and careful testing. Where an exercise
needs an address or a bit position, you may use the CMSIS header
`third_party/cmsis/device-stm32f4/stm32f446xx.h`.

## Exercise 1 — Which kind of chip? (★, concept)

For each product choose a microcontroller, an application processor, a wireless SoC or an FPGA.
Give the one or two requirements that decide it, and say what the software will look like (what
runs, where it is stored, what happens at power-up).

1. A room thermostat that runs for two years on batteries and drives a relay.
2. A doorbell that records video, stores it and serves a web page.
3. A mains-powered plug switched from a phone over Wi-Fi.
4. An instrument that timestamps edges on 40 inputs at once with 10 ns resolution.

## Exercise 2 — Decode by hand (★★, analysis)

For each address on an STM32F446RE give the architectural region, what is there (memory or
peripheral and register), the bus where that applies, and the RCC register and bit that must be
set before access, if any. Do it without `addr2region`; then use the tool to check what it can.

1. `0x08004000`
2. `0x2001C010`
3. `0x40013800`
4. `0x40020C14`
5. `0x42000000` (read section 3 of the chapter on bit-banding first)
6. `0xE000E100`
7. `0x00000010`, with BOOT0 low (what does the core use the word there for?)

## Exercise 3 — Predict the clocks (★★, predict-the-output)

A board starts from reset and firmware configures: PLL source HSI, `PLLM` = 16, `PLLN` = 336,
`PLLP` = 4, `PLLQ` = 7; AHB prescaler 1, APB1 prescaler 2, APB2 prescaler 1; system clock
switched to the PLL.

1. Give SYSCLK, HCLK, PCLK1, PCLK2, both timer clocks and the 48 MHz domain.
2. How many flash wait states are needed at 3.3 V, and at what point in the sequence must they
   be set?
3. A USART2 driver still writes `BRR = 0x8B`, correct for the reset clock at 115200 baud. What
   baud rate appears on the wire?

## Exercise 4 — Predict the reset flags (★★, predict-the-output)

Firmware prints, on every boot, the names of all reset flags that are set in `RCC->CSR`. It
never writes `RMVF`. The board is (a) powered up, later (b) reset by the independent watchdog,
later (c) reset with the black button. Power stays on throughout.

1. Which flags are printed at each of the three boots?
2. What would be printed at (b) and (c) if the firmware cleared the flags after printing?

## Exercise 5 — Why is the board dead? (★★, debugging)

The goal of this fragment is to drive LD2 (PA5) and use USART2 on PA2/PA3. After flashing it,
nothing happens on the LED or the serial port, and the debug probe can no longer connect.

```c
RCC->APB1ENR = RCC_AHB1ENR_GPIOAEN;       /* line 1: clock for GPIOA   */
RCC->APB2ENR |= RCC_APB1ENR_USART2EN;     /* line 2: clock for USART2  */
GPIOA->MODER = (1u << 10);                /* line 3: PA5 as output     */
GPIOA->ODR |= (1u << 5);                  /* line 4: LED on            */
```

Find every fault. For each, say exactly which hardware is affected and which symptom it
explains. Then write the corrected fragment (LED plus pin setup for the UART; baud rate
configuration is not required) and say how you would recover the locked-out board.

## Exercise 6 — Reset cause (★★, implementation)

Write `const char *reset_cause(uint32_t csr);`. The argument is a value read from `RCC->CSR`.
Return the single most specific cause of the last reset as one of these strings:
`"low-power"`, `"window-watchdog"`, `"independent-watchdog"`, `"software"`, `"power-on"`,
`"brown-out"`, `"pin"`, or `"unknown"` if no reset flag is set. Assume the flags were cleared
before that reset. Write tests on the host that include values with several flags set, and
justify your ordering. No hardware access: the function takes a value.

## Exercise 7 — Bit-band aliases (★★, analysis and implementation)

The first 1 MiB of the SRAM and Peripheral regions is mapped, one 32-bit word per bit, into an
alias region that starts `0x02000000` above the region base.

1. Derive the formula for the alias address of bit `b` of the byte at address `A`.
2. Check it against `SRAM2_BB_BASE` in the CMSIS header.
3. Implement `uint32_t bitband_alias(uint32_t addr, unsigned bit);` which returns the alias
   address, or 0 when the request is not bit-bandable. `bit` may be 0–31 when `addr` is a
   32-bit register. Decide what happens at the last byte of the 1 MiB range and test it.
4. Why is a write through the alias safe against an interrupt when `REG |= mask` is not?

## Exercise 8 — Pin puzzle (★★★, design)

The table below describes an **invented** 11-pin part, so that no datasheet is needed. Each pin
can carry one of its listed functions, or be a plain GPIO.

| Pin | Available functions |
|---|---|
| P0 | ADC, UART_TX |
| P1 | ADC, UART_RX |
| P2 | UART_TX, PWM |
| P3 | UART_RX, I2C_SCL |
| P4 | SPI_SCK, PWM |
| P5 | SPI_SCK, ADC (the board also wires its LED here) |
| P6 | SPI_MISO, PWM, I2C_SCL |
| P7 | SPI_MOSI, ADC, I2C_SDA |
| P8 | I2C_SDA, SPI_MISO |
| P9 | SPI_MOSI, UART_TX |
| P10 | PWM, ADC |

1. Assign UART (TX, RX), SPI (SCK, MISO, MOSI), I2C (SCL, SDA), two ADC inputs and one PWM
   output, keeping the LED usable. Show the order in which you made the decisions.
2. Marketing now asks for a second PWM output. Is it possible? Prove your answer and give the
   engineering options.
3. What would you do before committing the assignment to a schematic on a real part?

## Exercise 9 — Power arithmetic (★★, analysis)

1. A supply connection has 20 nH of inductance and the logic behind it draws a 30 mA step in
   2 ns, with no local capacitor. Estimate the voltage drop.
2. 20 mV of noise appears on VDDA/VREF+ of a 12-bit ADC with a 3.3 V reference. How many counts
   is that?
3. A node wakes for 5 ms every 2 s drawing 12 mA and sleeps at 3 µA otherwise, from a 220 mAh
   cell. Estimate its life. Repeat with a 300 µA sleep current. Which is the better use of a
   week's work in the first design: halving the wake time or halving the sleep current?

## Exercise 10 — Review a register dump (★★★, debugging)

A colleague's board uses an 8 MHz HSE, is "supposed to run at 180 MHz" and behaves erratically;
USB does not enumerate. The debugger shows:

```text
RCC->PLLCFGR = 0x27405A08
RCC->CFGR    = 0x0000100A
RCC->DCKCFGR = 0x00000000
```

Decode every field by hand, compute all clocks, list every limit that is violated, propose
corrected settings, and list what else the firmware must do (outside RCC's dividers) to run at
180 MHz.

## Exercise 11 — PLL solver (★★★★, implementation)

Write a host function

```c
typedef struct { uint32_t pllm, plln, pllp, pllq, vco_hz; } pll_cfg_t;
bool pll_solve(uint32_t src_hz, uint32_t sysclk_hz, bool need_48mhz, pll_cfg_t *out);
```

that finds main-PLL divider values producing exactly `sysclk_hz`, respecting the field ranges
and VCO limits of section 5. With `need_48mhz`, VCO/Q must be exactly 48 MHz; without it, choose
the smallest legal Q that keeps VCO/Q at or below 48 MHz. Among several solutions prefer the
highest VCO input frequency, then the lowest VCO output. The VCO frequency must be a whole
number of hertz. Return `false` for impossible or invalid requests. Test at least: 8 MHz to
180 MHz with and without USB, 8 MHz to 168 MHz with USB, 16 MHz to 84 MHz with USB, 25 MHz to
100 MHz, and two impossible requests.

## Exercise 12 — Choose a part (★★★, design)

A vehicle data logger records two CAN buses to an SD card, reads two analog sensors, runs from
the vehicle supply through your regulator, and must draw very little while the vehicle is off.
Peak traffic is 8 000 frames per second across both buses, each stored as a 16-byte record. SD
cards can stall a write for 250 ms. You expect 180 KiB of code and want firmware updates over
CAN with a fallback image. 500 units per year, hand-reworkable package, five-year production.

Three invented candidates:

| | A | B | C |
|---|---|---|---|
| Core, clock | Cortex-M0+, 64 MHz | Cortex-M4F, 180 MHz | Cortex-M7, 480 MHz |
| Flash / RAM | 256 KiB / 32 KiB | 512 KiB / 128 KiB | 2 MiB / 1 MiB |
| CAN controllers | 1 | 2 | 2 |
| SD interface | SPI only | SDIO 4-bit | SDMMC 4-bit |
| Stop current | 3 µA | 100 µA | 300 µA |
| Package | LQFP48 | LQFP64 | BGA only |
| Unit price | low | medium | high |

Choose one. Show the data-rate, RAM and flash calculations behind the choice, say why each
rejected part fails, and name the first thing you would prototype and what result would make
you change your mind.
