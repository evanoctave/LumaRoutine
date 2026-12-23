---
id: tb-4-04-gpio-solutions
title: "GPIO — worked solutions"
type: doc
domain: embedded
tags: [gpio, solutions]
status: draft
updated: 2026-12-22
---

# 4.04 — GPIO: worked solutions

Compiled sources are next to this file. `make test` runs the self-checking ones (exercises 8, 9
and 11); `make run` runs the listing of exercise 3. All run against host models, not hardware.

## Solution 1

1. All three use **open-drain**. To signal, write 0 (the N-MOS pulls the line low); to stop, write
   1 (the pin is released and the resistor raises the line).
2. The push-pull pin, idle, has its `ODR` bit at 1, so its P-MOS connects the line to VDD. When
   another device signals, that device's N-MOS connects the same line to ground. Current flows
   from VDD through the two transistors, limited only by their on-resistances: far above the pin
   ratings. The line settles at an intermediate voltage that receivers may read either way. The
   signal is lost and pins may be damaged.
3. No. `ODR` records only what this device asked for. `IDR` shows the wire, and reads 1 only if
   *nobody* is pulling it low. In analog mode the Schmitt trigger is off and `IDR` reads 0 whatever
   the wire does.

## Solution 2

Port B resets with `MODER = 0x0000_0280` (PB3 and PB4 are debug pins in alternate mode),
`OSPEEDR = 0x0000_00C0`, `PUPDR = 0x0000_0100`, everything else 0. Change only the fields of pins
0, 8 and 9:

| Register | Fields changed | Final value |
|---|---|---|
| `MODER` | bits 1:0 = 01, 17:16 = 10, 19:18 = 10 | `0x000A0281` |
| `OTYPER` | bits 8 and 9 = 1 | `0x00000300` |
| `OSPEEDR` | bits 17:16 = 01, 19:18 = 01 | `0x000500C0` |
| `PUPDR` | bits 17:16 = 01, 19:18 = 01 | `0x00050100` |
| `AFR[0]` | none | `0x00000000` |
| `AFR[1]` | bits 3:0 = 4, 7:4 = 4 | `0x00000044` |

Enable bit 1 (`GPIOBEN`) of `RCC_AHB1ENR` before any of it. If you got `MODER = 0x000A0001`, you
assigned instead of modifying and disconnected PB3 and PB4.

## Solution 3

Source: `ex03_predict.c`. The output of `make run`:

```console
BSRR <- 0x00FF000F   ODR = 0x000F   BSRR reads 0x00000000
BSRR <- 0x00010001   ODR = 0x000F   BSRR reads 0x00000000
BSRR <- 0x80008000   ODR = 0x800F   BSRR reads 0x00000000
BSRR <- 0x00000000   ODR = 0x800F   BSRR reads 0x00000000
BSRR <- 0xFFFF0000   ODR = 0x0000   BSRR reads 0x00000000
```

- **A**: reset half `0x00FF`, set half `0x000F`. Pins 4–7 are reset. Pins 0–3 are named in both
  halves and set wins.
- **B**: pin 0 in both halves: set wins, it was already 1.
- **C**: pin 15 in both halves: set wins, it becomes 1.
- **D**: zeros mean "no action".
- **E**: all sixteen pins reset.

`BSRR` is write-only and reads as zero in every case.

## Solution 4

1. $R = (3.3 - 0.3 - 2.2)/0.003 = 267\ \Omega$; the next E24 value up is **270 Ω**. Then
   $I = 0.8/270 = 2.96\ \text{mA}$, total $8 \times 2.96 = 23.7\ \text{mA}$, and
   $P = I^2R = 2.4\ \text{mW}$ per resistor.
2. Per pin: $I_{IO}$ (absolute maximum ratings, current characteristics), and the current at which
   $V_{OH}$ is specified (output voltage characteristics). Summed: $\Sigma I_{IO}$ and
   $\Sigma I_{VDD}$ (current characteristics), adding **every** other pin load on the chip to the
   23.7 mA, plus the footnotes that restrict particular pin groups. The supply must also deliver
   it on top of the MCU's own consumption.
3. The headroom is $3.0 - V_F$, between $+0.2$ and $-0.2\ \text{V}$. With 270 Ω the best part gets
   about $0.2/270 = 0.7\ \text{mA}$ and the worst may be dark; brightness differs from LED to LED
   and moves with temperature and supply. No resistor value fixes missing headroom. Supply the LEDs
   from a higher rail and switch each with a transistor (or a sink-driver array or constant-current
   LED driver), keeping the higher voltage off the pins.

## Solution 5

| Line | Defect | Effect |
|---|---|---|
| 1 | port written before its clock is enabled | the write is discarded |
| 1 | `1u << 5` is not PA5's field; bit 5 is the upper bit of **PA2's** field (bits 5:4) | had it landed, PA2 changes role and PA5 stays an input |
| 2 | no read-back after enabling the clock | the next access may be lost |
| 3 | assigns the whole `MODER` | PA13/PA14 stop being SWDIO/SWCLK (debugger lost); PA5 is left an input (LED dark) |
| 4 | `AFR[1]` covers pins 8–15 | configures PA10 and PA11; PA2/PA3 keep AF0 (console silent) |
| 4 | `\|=` without clearing | wrong AF number if the field was not zero |
| 3–4 | `MODER` switched before `AFR` | pin briefly belongs to AF0 |
| 5 | read-modify-write of `ODR` | races with any handler that drives port A |

```c
void led_and_uart_pins_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    (void)RCC->AHB1ENR;

    GPIOA->AFR[0] = (GPIOA->AFR[0] & ~((0xFu << 8) | (0xFu << 12))) | (7u << 8) | (7u << 12);
    GPIOA->BSRR = 1u << 5;                                      /* latch first: LED on */
    GPIOA->MODER = (GPIOA->MODER & ~((3u << 4) | (3u << 6) | (3u << 10)))
                 | (2u << 4) | (2u << 6) | (1u << 10);          /* mode last */
}
```

The console also needs the USART2 peripheral clock and configuration, which are not GPIO.
To recover the probe, connect **under reset**: the probe holds NRST low while attaching, so the
pins are still in their reset (debug) state, then erases or reprograms the flash before the bad
code runs.

## Solution 6

The main statement is L (load), M (modify), S (store).

| Interrupt arrives | Sequence | Final `ODR` |
|---|---|---|
| before L | handler: `0x0020 → 0x00A0`; main loads `0x00A0`, stores `0x0080` | `0x0080` (correct) |
| between L and S | main holds `0x0020`; handler stores `0x00A0`; main stores `0x0000` | `0x0000` (**wrong**, toggle lost) |
| after S | main: `0x0000`; handler toggles | `0x0080` (correct) |

2. Not here. The handler runs to completion while the main code is suspended; main cannot run
   between the handler's load and store. It would be possible if a higher-priority interrupt did
   the other update and preempted this handler.
3. (a) Main writes `GPIOA->BSRR = 1u << (5 + 16);`. One store, no added interrupt latency, and it
   is correct even though the handler still uses `^=`, because the handler's own read-modify-write
   cannot be interrupted by main. (b) Mask interrupts around the main statement. Correct with any
   handler at or below the masked priority, but it adds latency and every future writer of `ODR` in
   the main loop must remember it. `volatile` repairs nothing: it forces the load and store to
   happen, it does not join them.

## Solution 7

1. $t = -RC\ln(0.3) = 1.204 \times 40\,000 \times 100\times10^{-12} = 4.8\ \mu\text{s}$, longer
   than a whole 400 kHz period (2.5 µs).
2. The line is at $0.3\,V_{DD}$ at
   $t_1 = -RC\ln 0.7$ and at $0.7\,V_{DD}$ at $t_2 = -RC\ln 0.3$, so
   $t_r = t_2 - t_1 = RC\ln(0.7/0.3) = 0.847\,RC$. Then
   $R \le 300\times10^{-9} / (0.847 \times 100\times10^{-12}) = 3.54\ \text{k}\Omega$.
3. When a device pulls low it must sink the resistor's current and still reach a valid low:
   $R \ge (V_{DD} - V_{OL})/I_{OL} = (3.3 - 0.4)/0.003 = 967\ \Omega$. A value such as 2.2 kΩ
   lies inside the window.

## Solution 8

Source: `ex08_port_write.c`.

```c
const uint32_t set   = (uint32_t)(mask & value);
const uint32_t reset = (uint32_t)(mask & (uint16_t)~value);
port->BSRR = (reset << 16) | set;
```

Why it meets the requirements: there is one store, so all selected pins change together; there
is no read, so there is no stale copy for an interrupt to invalidate; pins outside `mask` receive
zeros in both halves, meaning "leave alone". Writing `ODR` as `(ODR & ~mask) | (value & mask)`
also changes the pins together but loses a concurrent update. Two `BSRR` writes (reset, then set)
create the intermediate pattern that the exercise forbids.

## Solution 9

Source: `ex09_history_debounce.c`.

```c
*hist = (uint16_t)((uint16_t)(*hist << 1) | (raw_closed ? 1u : 0u));
return (*hist & 0x1FFFu) == 0x0FFFu;    /* one 0 followed by twelve 1s */
```

The pattern includes the preceding 0, so it matches on exactly one call: one sample later that 0
has moved to bit 13, outside the mask. Eleven ones can never form twelve.

The difference from the integrator: a held button with a single open sample (a dropout) produces a
**second** event after twelve more closed samples, because one 0 restarts the pattern. The
integrator loses one count and stays "pressed". For a button that toggles something this is a
double action, so either require a run of zeros before rearming (which needs a longer history or
extra state) or use a debouncer with separate release confirmation.

## Solution 10

1. PB6: floating from power-on (it may read low and select the flash), then driven **low** from
   the moment `MODER` becomes output, because the latch is 0, until the `gpio_write`. The first
   interval lasts for reset, start-up code and any earlier initialisation, or seconds while being
   programmed; the second a few instructions, longer if an interrupt lands there. PB7: floating
   until configured; the gate can charge by leakage or coupling and partly or fully open the valve.

```text
 PB6 (CS#)   ~~~~floating~~~~|__low__|------------- high
                             ^MODER=out  ^write 1
 PB7 (gate)  ~~~~floating (undefined)~~~~~~~~|______ low
                                             ^driven
```

2. Board: a pull-up on PB6 to the flash's supply; a pull-down on the PB7 gate (large enough to
   waste little current, small enough to hold the gate against leakage; tens of kilohms is usual);
   a flyback diode across the solenoid. Firmware, per pin: enable the port clock and read back;
   write the latch through `BSRR` (PB6 high, PB7 low); write `OTYPER`, `OSPEEDR`, `PUPDR`; write
   `MODER` last.
3. Firmware cannot act before it runs, so only resistors cover reset and programming. Resistors
   cannot help once the pin actively drives the wrong level, because a driver overpowers a pull.
4. Use a model that records, at **every** register write, the level of each driven pad (the lab's
   `mock_ever_driven_low`). Assert that PB6 was never driven low and PB7 never driven high. Final
   values are identical for the correct and the wrong order, so they cannot distinguish them.

## Solution 11

Source: `ex11_lckr_lock.c`.

```c
lckr->write(lckr->ctx, LCKK | pins);
lckr->write(lckr->ctx, pins);
lckr->write(lckr->ctx, LCKK | pins);
(void)lckr->read(lckr->ctx);
return (lckr->read(lckr->ctx) & LCKK) != 0u;
```

The model is a counter of the steps seen so far plus the mask used; any write that does not fit
resets it, and a read is what completes step 3. The caller must guarantee that no interrupt
handler accesses the same port's `LCKR` during the sequence, and should lock only after the pins
are fully configured, since the lock lasts until reset.

What is not proved: the model was written from the same reading of RM0390 as the function, so a
misreading passes both. Details such as exactly which interleaved accesses abort the sequence on
silicon are not established here. Confirming it needs a board: lock a pin, try to change its
`MODER`, and read it back.

## Solution 12

One workable plan. The AF numbers below are recalled for the STM32F446 and were **not checked
against the DS10693 table** (unverified); checking each is part of the exercise.

| Signal | Pin | Mode, type, pull, speed | AF | Initial / board need |
|---|---|---|---|---|
| SWDIO, SWCLK | PA13, PA14 | leave at reset | 0 | do not touch |
| USART2 TX, RX | PA2, PA3 | AF, push-pull; pull-up on RX; low/medium | 7 | on-board link |
| LD2 | PA5 | output, push-pull, low | — | low |
| B1 | PC13 | input, no internal pull | — | board resistor (check schematic) |
| I²C1 SCL, SDA | PB8, PB9 | AF, open-drain, no internal pull, low | 4 | external pull-ups |
| SPI2 SCK, MISO, MOSI | PB13, PB14, PB15 | AF, push-pull, speed as the clock needs | 5 | pull so the idle level is defined |
| SPI chip select | PB12 | output, push-pull | — | high; external pull-up |
| CAN1 RX, TX | PA11, PA12 | AF, push-pull | 9 | pull-up on TX (recessive) |
| PWM (TIM3_CH1) | PA6 | AF, push-pull | 2 | pull-down if it drives a load |
| Analog in | PA0 | analog, no pull | — | input within the analog supply range |
| Data ready | PB0 | input; EXTI line 0 | — | pull matching the sensor's idle level |

Conflicts to notice:

- SPI1's usual clock pin is PA5, the LED. Use SPI2 (as above) or SPI1 on PB3–PB5, which costs
  SWO trace.
- CAN1 can also use PB8/PB9, which I²C1 occupies; hence PA11/PA12.
- EXTI line 0 is shared by PA0, PB0, …: PA0 is analog here, so it raises no edge, but no other
  port's pin 0 can be an interrupt source.
- PC13 is one of the restricted-drive pins; as an input that is fine.

Unused pins: analog mode, no pull, set from one table after the used pins, excluding PA13 and
PA14 (and PB3 if trace is wanted). Also check in UM1724 which pins are already wired on the board
(oscillator pins, solder bridges).
