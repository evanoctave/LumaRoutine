---
id: tb-4-04-gpio
title: GPIO
type: chapter
domain: embedded
tags: [gpio, stm32f4, registers, bsrr, open-drain, pull-up, debounce, alternate-function, driver-design, register-mock]
difficulty: 2
status: draft
prerequisites: [tb-4-03-memory-mapped-io-and-registers, tb-1-06-bit-manipulation]
next: [tb-4-05-interrupts-and-exceptions, tb-4-06-timers-and-pwm]
verified: "host examples, exercise solutions and lab built with gcc 13.3 and clang 18.1 (-std=c11 -Wall -Wextra -Wpedantic -Werror, also with -fsanitize=address,undefined) on Linux x86-64 and run; lab tests fail on the skeleton and pass on the reference solution; examples/qemu built with arm-none-eabi-gcc 13.2.1 and run under QEMU 8.2.2 -M netduinoplus2 (QEMU does not model GPIO, so only the RAM-register part of that run is a test); register layout and bit positions checked at compile time against third_party/cmsis stm32f446xx.h; not built on macOS; nothing run on physical hardware; no numeric datasheet limit was checked against the datasheet PDF"
updated: 2026-12-22
---

# 4.04 — GPIO

> **Why this matters**
> Every other peripheral reaches the outside world through a pin, so a misconfigured pin makes a
> correct UART, SPI or timer driver look broken. GPIO is also where firmware first meets
> electricity: a wrong bit here can leave a motor switched on during reset, lose an update
> once a week, or destroy the pin. It is the first driver you will write for the STM32 driver
> library, and "blink an LED, read a button, now make it robust" is a standard interview opener.

## Learning objectives

After this chapter you can:

- Draw the circuits behind one STM32 pin and say which register bit controls each.
- Compute `MODER`, `OTYPER`, `OSPEEDR`, `PUPDR` and `AFR[0]`/`AFR[1]` for a given pin
  configuration, and write the clear-then-set code that applies it without disturbing other
  pins.
- Explain why `ODR |= bit` can lose an update and why a write to `BSRR` cannot.
- Find a pin's electrical limits in the datasheet and use them to size an LED resistor and to
  decide when a pin needs a transistor.
- Explain floating inputs, choose a pull resistor, and implement and test three debouncing
  strategies.
- Hand a pin to a peripheral through the alternate-function table.
- Say what every pin does between reset and your first line of code, and what to do with
  unused pins.
- Design a small GPIO driver API and unit-test it on a PC against a fake register block.

## Prerequisites and where this leads

You need [memory-mapped I/O and registers](../03-memory-mapped-io-and-registers/README.md)
(`volatile`, register structs) and
[bit manipulation](../../01-c-programming/06-bit-manipulation/README.md) (masks, shifts,
multi-bit fields). Ohm's law is enough for the electrical parts;
[DC circuit analysis](../../05-electronics-hardware/01-circuit-analysis-dc/README.md) goes
further.

This chapter stops at polling. Reacting to a pin edge with an interrupt (EXTI) is in
[interrupts and exceptions](../05-interrupts-and-exceptions/README.md); pins driven by a timer
are in [timers and PWM](../06-timers-and-pwm/README.md); switching real loads is in
[diodes and BJTs](../../05-electronics-hardware/03-diodes-and-bjts/README.md) and
[MOSFETs](../../05-electronics-hardware/04-mosfets/README.md). Driver structure in general is
[HAL and driver design](../21-hal-and-driver-design/README.md).

Everything below targets the STM32F446RE (reference manual RM0390). Nothing here was run on a
physical board; where behaviour is shown, it comes from a host model or from QEMU, and the
text says which.

## 1. What a pin is made of

A package pin is bonded to a *pad* on the silicon, and next to every pad sits the same small
set of circuits. A GPIO register bit is a wire that switches one of those circuits on or off.
Learn the circuits and the registers stop being a list to memorise.

```mermaid
flowchart LR
    ODR["ODR bit"] --> SEL{"MODER selects source"}
    PERO["peripheral output, chosen by AFR"] --> SEL
    SEL --> CTL["output control: MODER, OTYPER, OSPEEDR"]
    CTL --> PMOS["P-MOS switch to VDD"]
    CTL --> NMOS["N-MOS switch to VSS"]
    PMOS --> PAD(("pad"))
    NMOS --> PAD
    PUP["pull-up resistor to VDD, PUPDR"] --- PAD
    PDN["pull-down resistor to VSS, PUPDR"] --- PAD
    DIO["protection diodes"] --- PAD
    PAD --> SCH["Schmitt trigger, off in analog mode"]
    SCH --> IDR["IDR bit"]
    SCH --> PERI["peripheral input"]
    PAD --- ANA["analog switch to ADC or DAC"]
```

**The output driver** is two transistors used as switches: a P-channel MOSFET between the pad
and the supply `VDD`, and an N-channel MOSFET between the pad and ground `VSS`. Three
combinations are useful:

| P-MOS | N-MOS | Pad | Name |
|---|---|---|---|
| on | off | connected to VDD through a few tens of ohms | driving high |
| off | on | connected to VSS through a few tens of ohms | driving low |
| off | off | connected to nothing: *high impedance* (Hi-Z) | released |

(Both on would short the supply; the control logic never does that.)

In **push-pull** mode a 1 turns on the P-MOS and a 0 the N-MOS. The pin always forces the wire
to a level and can supply (*source*) or absorb (*sink*) current. Use it whenever this pin is
the only driver of the wire: LEDs, chip selects, SPI clocks, UART TX.

In **open-drain** mode the P-MOS is never used. A 0 pulls the wire low; a 1 *releases* it, and
a resistor to a supply must make the wire high. That handicap is the feature:

- Several open-drain outputs can share one wire. Any of them can pull it low; it is high only
  when all release it (a *wired-AND*), and no combination shorts two drivers together.
  [I2C](../12-i2c/README.md) is built on this, as are shared interrupt and reset lines.
- The pull-up resistor may go to a different voltage than the MCU's supply, so a 3.3 V pin can
  signal on a 5 V wire, if the pin tolerates that voltage (section 4).

If two push-pull outputs on one wire disagree, one's P-MOS and the other's N-MOS conduct from
VDD to VSS with only their on-resistance in the way: a meaningless voltage on the wire and far
more current than either pin is rated for.

**The input path** starts with a **Schmitt trigger**: a comparator with two thresholds instead
of one. The input reads 1 only after the voltage has risen above the upper threshold, and 0
only after it has fallen below the lower one. In between, it keeps its previous value. The gap
(*hysteresis*) is what turns a slow or noisy edge into one clean transition:

```
 V(pin) 3.3 V |                    ___-----------
              |                 _--
      V_T+    |..............._-..................   reads 1 once the pin RISES above V_T+
              |            _-^-_-       <- noise riding on a slow edge
      V_T-    |.........._-.......................   reads 0 only when it FALLS below V_T-
              |      _--
          0 V |------
 one threshold:  0000000001010111111111   chatter while the noise straddles the threshold
 Schmitt:        0000000000000111111111   one transition
```

The Schmitt trigger's output is sampled into the input data register every bus clock cycle,
so software can read the true level of a pin that it is also driving.

**Pull resistors** (tens of kilohms; the range is in the datasheet) can be switched in between
the pad and VDD (*pull-up*) or VSS (*pull-down*). They give an undriven input a defined level
and are overpowered by anything that actually drives the wire.

**Protection diodes** clamp the pad when its voltage leaves the supply range, protecting the
transistor gates from electrostatic discharge. They are a safety net for brief events, not a
current path to design with: the datasheet limits the *injection current* you may force
through them. On 5 V-tolerant pins the clamp towards VDD is built differently (section 4).

**The analog switch** connects the pad to the ADC or DAC
([ADC and DAC](../07-adc-and-dac/README.md)). In analog mode the Schmitt trigger is switched
off, because a digital input held at an intermediate voltage draws current; the pin reads 0.

**The alternate-function multiplexer** lets an on-chip peripheral (USART, SPI, timer…) drive
the output transistors and listen to the Schmitt trigger instead of the GPIO data registers
(section 7).

## 2. The registers of one port

Pins are grouped into *ports* of 16: `PA0`–`PA15`, `PB0`–`PB15`, up to port H on the F446.
Each port has a block of ten 32-bit registers (`examples/gpio_regs.h`; the layout is checked
against ST's header at compile time by `examples/qemu/cmsis_check.c`):

| Offset | Register | Bits per pin | Access | Controls |
|---|---|---|---|---|
| 0x00 | `MODER` | 2 | read/write | role of the pin: input, output, alternate function, analog |
| 0x04 | `OTYPER` | 1 | read/write | output stage: push-pull or open-drain |
| 0x08 | `OSPEEDR` | 2 | read/write | how fast the output transistors switch |
| 0x0C | `PUPDR` | 2 | read/write | pull-up, pull-down or neither |
| 0x10 | `IDR` | 1 | read-only | level on the pad now |
| 0x14 | `ODR` | 1 | read/write | output latch: level the driver should produce |
| 0x18 | `BSRR` | 1 + 1 | write-only | set and reset individual bits of `ODR` |
| 0x1C | `LCKR` | 1 (+ key bit 16) | read/write | freezes the configuration of chosen pins |
| 0x20 | `AFR[0]` (AFRL) | 4 | read/write | alternate-function number for pins 0–7 |
| 0x24 | `AFR[1]` (AFRH) | 4 | read/write | alternate-function number for pins 8–15 |

Port A is at `0x4002 0000`, each further port `0x400` higher (`GPIOC` = `0x4002 0800`).

The field for pin $n$ sits at bit $n$ in the 1-bit registers, at bit $2n$ in the 2-bit
registers, and at bit $4\,(n \bmod 8)$ of `AFR[n / 8]`. For PA5: `MODER` bits 11:10,
`OTYPER` bit 5, `AFR[0]` bits 23:20. For PC13: `MODER` bits 27:26, `AFR[1]` bits 23:20.

### First, the clock

To save power, every peripheral's bus clock is gated off at reset. A port without a clock
ignores writes. Bit $k$ of `RCC_AHB1ENR` (address `0x4002 3830`) enables port $k$:
`GPIOAEN` is bit 0, `GPIOCEN` bit 2, `GPIOHEN` bit 7.

```c
/* examples/gpio_drv.c (excerpt) */
    *rcc_ahb1enr |= RCC_AHB1ENR_GPIOEN(port_index);
    (void)*rcc_ahb1enr;      /* read back: gives the enable time to reach the port */
```

The read-back is not decoration: the enable needs a couple of bus clock cycles to take effect,
and an access in the very next instruction can be lost. ST's HAL clock-enable macros do the
same dummy read; the errata sheets of F4 parts describe the delay.

### MODER — what the pin is

| Value | Mode | Output transistors | Schmitt trigger |
|---|---|---|---|
| `00` | input | off | on |
| `01` | general-purpose output | driven from `ODR` | on |
| `10` | alternate function | driven by the peripheral selected in `AFR` | on |
| `11` | analog | off | **off** (`IDR` bit reads 0) |

The reset value is `00` for almost every pin: pins start as floating inputs. The exceptions
are the debug pins. `GPIOA_MODER` resets to `0xA800 0000` (PA13, PA14, PA15 in alternate
function mode: SWDIO, SWCLK, JTDI) and `GPIOB_MODER` to `0x0000 0280` (PB3, PB4). Code that
assigns a whole new value to `GPIOA->MODER` instead of changing one field disconnects the
debugger.

### OTYPER, OSPEEDR, PUPDR — how it behaves electrically

`OTYPER`: `0` push-pull, `1` open-drain. It applies in output *and* alternate-function mode
(an I2C pin is alternate function plus open-drain).

`OSPEEDR`: `00` low, `01` medium, `10` fast, `11` high speed (RM0390's names; ST's HAL calls
them low, medium, high, very high). It sets the edge rate, not a clock frequency; section 8
explains why the default should be the slowest setting.

`PUPDR`: `00` none, `01` pull-up, `10` pull-down, `11` reserved. The pulls work in input,
output and alternate-function mode and are disconnected in analog mode.

### The field-update idiom

Every field is changed the same way: read, clear the field, OR in the new value, write.
Clearing first makes the code correct whatever the field held before.

```c
/* examples/gpio_drv.c (excerpt) */
static void field_write(volatile uint32_t *reg, unsigned shift, uint32_t width_mask, uint32_t value)
{
    uint32_t v = *reg;
    v &= ~(width_mask << shift);
    v |= (value & width_mask) << shift;
    *reg = v;
}
```

`MODER |= 1u << 10` "works" for PA5 after reset only because the field happens to be `00`. If
it held `10` (alternate function), OR-ing in `01` yields `11`: analog.

### IDR, ODR, BSRR — the data

`IDR` is the Schmitt trigger's output for all 16 pins, in any mode except analog. `ODR` is a
latch: the level each pin *should* drive. It can be written at any time, even while the pin is
still an input. The two can legitimately differ: for an open-drain pin whose latch is 1
(released) while another device holds the wire low, `ODR` says 1 and `IDR` says 0. Read `IDR`
to learn what the wire is doing, `ODR` only to learn what you last asked for.

`BSRR` is a write-only register with two halves. Writing 1 to bit $n$ (0–15) sets `ODR` bit
$n$; writing 1 to bit $n + 16$ resets it; writing 0 anywhere does nothing. If both halves name
the same pin, set wins. It reads as zero. Section 3 explains why it exists.

### LCKR — freezing the configuration

A specific write sequence to `LCKR` (key bit set, clear, set, each time with the same pin
mask, then a read) freezes the configuration fields of the selected pins until the next reset,
so that a stray pointer cannot turn a pin that drives a power stage into something else.
Exercise 11 implements the sequence.

## 3. Setting pins atomically: BSRR versus read-modify-write of ODR

The obvious way to switch PA5 on is `GPIOA->ODR |= 1u << 5;`. That one C statement is three
machine operations: load `ODR` into a CPU register, OR in the bit, store the result. The CPU
can take an interrupt between any two instructions. Suppose an interrupt handler also changes
a pin of port A:

```mermaid
sequenceDiagram
    participant M as main code
    participant R as GPIOA ODR
    participant I as interrupt handler
    Note over R: ODR = 0x0000
    M->>R: load ODR, gets 0x0000
    I->>R: sets bit 7, ODR = 0x0080
    Note over M: OR in bit 5, result 0x0020
    M->>R: store 0x0020
    Note over R: ODR = 0x0020, bit 7 is lost
```

The main code stored a copy of the register that was already stale. Neither piece of code is
wrong alone, and the window is a few instructions wide, so the failure may appear once in
days. This is a *race condition*: the result depends on timing. It needs no RTOS; one
interrupt is enough.

`BSRR` removes the read. The value written says "set these, reset those, leave the rest", and
the port applies it to `ODR` in hardware within one clock cycle. With no read there is no
stale copy:

```c
/* examples/gpio_drv.c (excerpt) */
void gpio_write(gpio_pin_t pin, bool level)
{
    pin.port->BSRR = level ? GPIO_BSRR_SET(pin.pin) : GPIO_BSRR_RESET(pin.pin);
}
```

A single write to `BSRR` can also change several pins in the same clock cycle, some up and
some down, which a sequence of single-pin writes cannot do (exercise 8).

Toggling needs the current latch value, so it must read. The trick is to read `ODR` but write
`BSRR`:

```c
/* examples/gpio_drv.c (excerpt) */
    const uint32_t odr = pin.port->ODR;
    pin.port->BSRR = ((odr & bit) << 16) | (~odr & bit);
```

The write carries only this pin's bit, so a concurrent change to any *other* pin survives. Two
contexts toggling the *same* pin can still cancel each other; if that can happen, the pin has
two owners, and that is a design problem to fix, not a register problem.

The configuration registers have the same race and no `BSRR` equivalent. The answer is
structural: configure pins during start-up, before interrupts that touch the port are enabled.

## 4. Electrical limits: what a pin survives and what it guarantees

The reference manual describes registers. The *datasheet* (DS10693 for the STM32F446xC/E)
describes volts and amps, in two kinds of table that must not be confused:

- **Absolute maximum ratings**: beyond these the part may be damaged. They are not operating
  points. A design that runs *at* an absolute maximum is already wrong.
- **Operating conditions / characteristics**: within these the part meets its specification.
  Every guaranteed number comes with test conditions; the number means nothing without them.

This chapter deliberately quotes no limit from memory. Open the datasheet and fill in this
table yourself:

| Quantity | Typical symbol | Datasheet location |
|---|---|---|
| Highest and lowest voltage allowed on a pin (separate rows for FT and other pins) | $V_{IN}$ | Absolute maximum ratings → voltage characteristics |
| Current one pin may sink or source | $I_{IO}$ | Absolute maximum ratings → current characteristics |
| Total current of all pins together, and through the supply pins | $\Sigma I_{IO}$, $\Sigma I_{VDD}$ | same table |
| Current that may be forced through the protection diodes | $I_{INJ(PIN)}$ | same table |
| Input thresholds and hysteresis | $V_{IL}$, $V_{IH}$, $V_{HYS}$ | I/O port characteristics → I/O static characteristics |
| Pull-up and pull-down resistance, input leakage | $R_{PU}$, $R_{PD}$, $I_{lkg}$ | same table |
| Output voltage at a stated load current | $V_{OL}$, $V_{OH}$ | I/O port characteristics → output voltage characteristics |
| Rise/fall time and maximum frequency per `OSPEEDR` setting | $t_r$, $t_f$, $f_{max}$ | I/O port characteristics → I/O AC characteristics |

How to read what you find:

**Per-pin current is not the whole budget.** The total over all pins is far smaller than
(number of pins) × (per-pin limit): twenty LEDs, each within its pin's limit, can exceed it.

**An output is a voltage source with series resistance.** $V_{OL}$ is the highest voltage a
pin driving low is guaranteed to show *at the stated sink current*; $V_{OH}$ the lowest when
driving high. Draw more and the levels degrade: if a table guaranteed, say,
$V_{OL} \le 0.4\ \text{V}$ at $8\ \text{mA}$, the N-MOS behaves like at most
$0.4 / 0.008 = 50\ \Omega$, and at $20\ \text{mA}$ the pin would sit near $1\ \text{V}$: no
longer a valid low. Budget single-digit milliamps when the signal must stay a logic level.

**Inputs have a forbidden zone.** A voltage at or below $V_{IL}$ is guaranteed to read 0; at or
above $V_{IH}$ guaranteed to read 1. For CMOS inputs these are roughly $0.3\,V_{DD}$ and
$0.7\,V_{DD}$ (about 1 V and 2.3 V at 3.3 V; the datasheet gives the exact formulas). Between
them the reading is undefined. The *noise margin* between a driver and a receiver is
$V_{OH(driver)} - V_{IH(receiver)}$ for a high and $V_{IL(receiver)} - V_{OL(driver)}$ for a
low; both must be positive with room to spare.

**5 V tolerance is per pin, with conditions.** In the pin definition table every pin has an
*I/O structure* code: `FT` means five-volt tolerant; other codes mark pins that are not (for
example pins wired straight to the ADC). Before connecting a 5 V signal check that the pin is
`FT`, that it is not in analog mode, the limit in the voltage characteristics table (which
may be stated relative to $V_{DD}$, so an unpowered MCU may not be tolerant at all), and the
footnotes about the internal pulls. On a non-FT pin, 5 V forward-biases the protection diode
into $V_{DD}$ and can lift the 3.3 V rail or damage the pin.

**Some pins are weaker than the rest.** The pin table's footnotes single out pins with
restricted drive (on F4 parts PC13–PC15, supplied through the backup-domain switch).

## 5. Driving loads

### An LED

An LED is a diode: once its forward voltage $V_F$ is reached, current rises steeply with
voltage, so it cannot be connected across a voltage source directly. A series resistor sets
the current. With the LED between the pin and ground (lit when the pin is high):

$$R = \frac{V_{OH} - V_F}{I_{LED}}$$

Worked numbers for an indicator: $V_{DD} = 3.3\ \text{V}$; assume the pin drops
$0.3\ \text{V}$ at this load, so $V_{OH} = 3.0\ \text{V}$; a red LED with $V_F = 2.0\ \text{V}$
(from *its* datasheet); target $I_{LED} = 4\ \text{mA}$, plenty for a modern indicator LED:

$$R = \frac{3.0 - 2.0}{0.004} = 250\ \Omega \;\rightarrow\; \text{use } 270\ \Omega \text{ (next standard value up)}
\;\Rightarrow\; I = \frac{1.0}{270} = 3.7\ \text{mA}$$

The resistor dissipates $I^2R = (0.0037)^2 \times 270 \approx 3.7\ \text{mW}$, far below any
resistor's rating. Round *up* so that tolerances reduce the current rather than raise it.

Two things follow. The margin $V_{OH} - V_F$ sets how well the current is defined: a blue or
white LED with $V_F \approx 3\ \text{V}$ leaves almost nothing across the resistor at 3.3 V,
so its brightness varies wildly with supply and temperature; drive it from a higher rail
through a transistor. And the LED can equally be wired from $V_{DD}$ to the pin and lit by
driving *low* (the pin sinks), so "on" is not always "high".

### Why not a motor or a relay

A small relay coil or DC motor needs tens to hundreds of milliamps, often at 5 V or 12 V. A
pin offers single-digit milliamps at 3.3 V. Three separate problems:

1. **Current**: the load would pull the pin far outside its ratings, and the supply dip can
   reset the MCU.
2. **Voltage**: the load's supply is higher than anything the pin may see.
3. **Inductance**: a coil resists changes of current. When the switch opens, the coil drives
   its voltage as high as it takes to keep current flowing, hundreds of volts if nothing
   limits it. That spike destroys whatever was switching it.

The answer is a transistor used as a switch: the pin controls a MOSFET or BJT, the transistor
carries the load current from the load's own supply, and a *flyback diode* across the coil
gives the current a path at turn-off. Sizing them is in
[diodes and BJTs](../../05-electronics-hardware/03-diodes-and-bjts/README.md) and
[MOSFETs](../../05-electronics-hardware/04-mosfets/README.md). One GPIO fact belongs here: the
gate hangs on a pin that *floats* until your code configures it (section 8), so it needs its
own resistor to ground or the load may switch on during reset.

## 6. Reading inputs

### A floating input reads noise

A CMOS input is the gate of a transistor: a tiny capacitor that draws essentially no current.
Left unconnected it holds whatever charge leaks or couples onto it; a finger nearby, a
neighbouring signal or mains hum all move it, and software sees a value that changes for no
reason. An input resting near mid-supply also wastes current in its input stage.

So every input needs something that defines its level when nothing drives it. For a push
button there are two wirings:

| Wiring | Idle | Pressed | Name |
|---|---|---|---|
| resistor to VDD, button to ground | 1 | 0 | active-low, pull-up |
| resistor to ground, button to VDD | 0 | 1 | active-high, pull-down |

Active-low with a pull-up is the common one: only a ground wire runs to the switch, not a
supply wire that could be shorted. The resistor can be internal (`PUPDR`) or external.

### Choosing the resistor

Two forces act on the value. While the button is pressed, the resistor wastes
$I = V_{DD}/R$: $82\ \mu\text{A}$ for $40\ \text{k}\Omega$ at 3.3 V. When it is released, the
resistor must charge the wire's stray capacitance $C$, and the voltage rises as
$V(t) = V_{DD}\,(1 - e^{-t/RC})$. The time to reach $V_{IH} = 0.7\,V_{DD}$ is

$$t = -RC \ln(1 - 0.7) \approx 1.2\,RC$$

For $R = 40\ \text{k}\Omega$ and $C = 50\ \text{pF}$ that is $1.2 \times 40{\,}000 \times 50
\times 10^{-12} = 2.4\ \mu\text{s}$: irrelevant for a button, far too slow for a 400 kHz bus.
A larger resistor wastes less but gives slower edges and less noise immunity. Internal pulls
suit buttons and configuration straps; buses and long wires get external resistors sized for
the job ([transient analysis](../../05-electronics-hardware/02-transient-and-ac-analysis/README.md)
derives the exponential).

### Contacts bounce

A switch is two pieces of springy metal that rebound several times before settling. For a
few milliseconds (sometimes tens; it depends on the switch, its age and how it is pressed)
the circuit opens and closes repeatedly. Release does the same.

```
          released        |<- bounce: ~1 to 10+ ms ->|          pressed
 PC13  ----------------+   +-+  +---+ +-+
 (pull-up, switch      |   | |  |   | | |
  to ground)           +---+ +--+   +-+ +------------------------------
                       ^ first contact               ^ contact at rest
```

A CPU sampling the pin a million times a second sees every one of those edges: code that
counts presses counts five, and an edge-triggered interrupt fires five times. *Debouncing*
means deciding what the human did from what the contact did. It can be done with parts (a
capacitor across the switch, with the Schmitt trigger squaring up the slow edge) or in
software, which is free. Three strategies cover almost every case; all are implemented in
`examples/debounce.c` and compared in the worked example.

**1. Lock-out (time-based).** Believe the first change immediately, then ignore the input for
a fixed time longer than the worst bounce. Response is instant and the code is tiny, but it
believes *any* first change, including a noise spike that no finger caused.

```c
/* examples/debounce.c (excerpt) */
    if (d->locked && (uint32_t)(now_ms - d->changed_at_ms) >= d->lockout_ms) {
        d->locked = false;
    }
    if (!d->locked && raw != d->state) {
        d->state = raw;              /* believe the first edge at once ... */
        d->changed_at_ms = now_ms;
        d->locked = true;            /* ... and stop listening while the contact bounces */
    }
```

Note the time comparison. In unsigned arithmetic `now_ms - then_ms` is the elapsed time even
when the counter has wrapped past zero in between; `now_ms > then_ms + timeout` is not. A
32-bit millisecond counter wraps after 49.7 days, which is when the second form fails.

**2. Integrator (counter).** Sample at a fixed period. A counter goes up on each "closed"
sample and down on each "open" one, saturating at 0 and at a maximum $N$. The output becomes
1 only when the counter reaches $N$ and 0 only when it returns to 0: a digital low-pass
filter with hysteresis. Bounce and isolated noise samples move the counter but not the
output. The price is a latency of at least $N$ sample periods.

**3. State machine.** Make the uncertainty explicit: besides *released* and *pressed* there
are two *pending* states in which a change has been seen but not yet confirmed by $N$
consecutive agreeing samples; a disagreeing sample cancels the candidate. The machine emits
*events* ("pressed", "released") exactly once and extends naturally to long-press,
double-click and auto-repeat
([state machines in C](../../01-c-programming/09-function-pointers-callbacks-state-machines/README.md)).

```mermaid
stateDiagram-v2
    [*] --> RELEASED
    RELEASED --> PRESS_PENDING: raw closed, count = 1
    PRESS_PENDING --> RELEASED: raw open
    PRESS_PENDING --> PRESSED: count reaches N, emit PRESS
    PRESSED --> RELEASE_PENDING: raw open, count = 1
    RELEASE_PENDING --> PRESSED: raw closed
    RELEASE_PENDING --> RELEASED: count reaches N, emit RELEASE
```

**Choosing the numbers.** The confirmation time must exceed the longest bounce of *your*
switch; measure it with a logic analyzer or oscilloscope
([test equipment](../../05-electronics-hardware/14-test-equipment-oscilloscopes-logic-analyzers/README.md)).
People do not notice a delay of a few tens of milliseconds, so 10–20 ms of confirmation
sampled every 1–5 ms is a common starting point.

### Edges as interrupts: EXTI

Polling a pin every millisecond is sufficient for buttons. When the CPU must sleep until a
pin changes, or an edge must be timestamped, the pin is routed to the *external interrupt*
controller: `SYSCFG_EXTICR` selects which port feeds EXTI line $n$ (pin $n$ of exactly one
port), `EXTI_RTSR`/`EXTI_FTSR` select the edge, `EXTI_IMR` unmasks the line, and the handler
acknowledges it in `EXTI_PR`. PC13 arrives on line 13, which shares `EXTI15_10_IRQn` with
lines 10–15. An interrupt does not remove bounce: the edge wakes the system, a debouncer
still decides. The mechanics are in
[interrupts and exceptions](../05-interrupts-and-exceptions/README.md).

## 7. Alternate functions

A USART, SPI or timer is a block of logic inside the chip with signals that need to reach a
pin. There are far more peripheral signals than pins, so each pin has a 16-way multiplexer in
front of its output driver and after its input buffer. `MODER = 10` gives the pin to the
multiplexer; the pin's 4-bit `AFR` field selects which of AF0–AF15 is connected.

Which peripheral is behind which number, for each pin, is fixed in silicon and listed in the
datasheet's **alternate function table**: one row per pin, one column per AF number. There is
a loose pattern (AF7 is mostly USART1–3, AF4 mostly I2C, AF5 mostly SPI1/2) but the table is
the only authority, and it differs between chips of the same family.

The procedure, for USART2 on the Nucleo's virtual COM port:

1. Find the signal in the table: `USART2_TX` appears in the PA2 row under AF7, `USART2_RX` in
   the PA3 row under AF7. (Signals often appear on several pins; the board designer chose.)
2. Enable the port's clock (`RCC_AHB1ENR`) *and* the peripheral's clock (a different RCC
   register).
3. Set type, speed and pull as the signal needs (push-pull for UART TX; open-drain for I2C).
4. Write the AF number into the pin's `AFR` field: PA2 → `AFR[0]` bits 11:8 = 7.
5. Set `MODER` to `10` last.

The order of 4 and 5 matters. If `MODER` is switched first, the pin is briefly connected to
whatever number `AFR` holds, AF0 after reset. Usually that is harmless; on some pins AF0 is a
clock output. The right order costs nothing.

Three consequences: a pin carries one function at a time; choosing pins for a board is a
puzzle of non-overlapping table entries (CubeMX's pin planner solves it, and you should be
able to do it by hand); and analog inputs are not alternate functions. ADC channels are listed
as "additional functions", selected by analog mode plus the ADC's own channel selection.

## 8. Speed, reset state and unused pins

### Output speed is an EMC decision

`OSPEEDR` changes how hard the output transistors are driven, and so how fast the pin's
voltage changes. A faster edge contains higher frequencies: most of the energy of a digital
edge lies below the *knee frequency* $f_{knee} \approx 0.5 / t_r$, where $t_r$ is the 10–90 %
rise time (Johnson & Graham). A 2 ns edge reaches 250 MHz and a 20 ns edge 25 MHz, even if the
pin toggles once a second. Fast edges on wires longer than a few centimetres ring, couple into
neighbouring traces, radiate, and pull current spikes through the supply pins that disturb the
chip's own ground.

So choose the *slowest* setting that meets the signal's timing: low speed for LEDs, chip
selects, ordinary UART baud rates and I2C; faster settings only where the period demands it,
after checking the I/O AC characteristics table for your supply voltage and load capacitance.
"High speed everywhere, to be safe" is the opposite of safe
([signal integrity](../../05-electronics-hardware/09-signal-integrity/README.md)).

### What pins do before your code runs

From power-on until your initialisation runs (after reset and the
[start-up code](../02-bare-metal-programming-and-startup/README.md)), every pin except the
debug pins is a floating input. The same holds while the chip is held in reset or being
programmed, which can last seconds. During that time the *board* defines every signal:

- A transistor gate driving a heater, motor or valve needs a pull-down so the load stays off.
- An active-low chip select or enable needs a pull-up so the device stays deselected.
- A bus transceiver's enable needs a resistor to its inactive level.

When firmware takes over, it must not disturb those levels. Because `ODR` can be written while
the pin is still an input, the glitch-free order for an output is: write the latch (through
`BSRR`), set type, speed and pull, and switch `MODER` to output *last*. Done the other way
round, the pin drives the old latch value (0 after reset) for a few instructions: a low pulse
on a line that should have stayed high. The lab's tests detect exactly that.

### Unused pins

A pin with nothing connected should not stay a floating input: it wastes current and picks up
interference. ST's GPIO application note recommends analog mode for lowest consumption (the
input stage is off); output driven low and input with a pull resistor are the usual
alternatives. Pick one policy, apply it to every unused pin in one table, and remember that
the debug pins are not "unused" ([low-power design](../25-low-power-design/README.md)).

## 9. A small driver API, and testing it without hardware

A driver is a contract: what the caller may ask for and what is guaranteed in return. For one
pin the terms are few:

```c
/* examples/gpio_drv.h (excerpt) */
typedef struct {
    gpio_mode_t  mode;
    gpio_otype_t otype;      /* meaningful in OUTPUT and ALTERNATE mode */
    gpio_speed_t speed;      /* meaningful in OUTPUT and ALTERNATE mode */
    gpio_pull_t  pull;
    uint8_t      alternate;  /* AF number 0..15; meaningful in ALTERNATE mode only */
} gpio_config_t;

typedef struct { gpio_regs_t *port; uint8_t pin; } gpio_pin_t;

gpio_status_t gpio_init(gpio_pin_t pin, const gpio_config_t *cfg);
void gpio_write(gpio_pin_t pin, bool level);
bool gpio_read(gpio_pin_t pin);
void gpio_toggle(gpio_pin_t pin);
```

The decisions behind these few lines are the transferable part:

- **A configuration struct, not six parameters.** Call sites name their fields, a board's pins
  become a `const` table in flash, and a new option does not break every caller.
- **A pin is a value** (`port` + `pin`), passed by value: two words, no lifetime to manage.
- **The driver never names an address.** The caller supplies the register block:
  `(gpio_regs_t *)0x40020000` on the target, a struct in RAM in a test. This one choice makes
  the driver testable on a PC.
- **Errors are detected before any write.** A half-applied configuration is worse than none.
- **`MODER` is written last**, for the reasons of sections 7 and 8.
- **`gpio_write` is one store to `BSRR`**, so it may be called from interrupt handlers; the
  header says which functions are not safe to call concurrently, and why.
- **Scope is deliberately small.** No locking, EXTI, port-wide writes or active-low
  abstraction. Where those belong is part of designing your own driver library.

### Testing against a fake register block

QEMU's STM32F4 machine does not model GPIO ports (writes vanish, reads return 0), and even
real hardware cannot tell a test program "the pin glitched for 200 ns". So the driver is
tested on the host against a *model* of a port, `examples/gpio_fake.c`:

```c
/* examples/gpio_fake.h (excerpt) */
typedef struct {
    gpio_regs_t regs;        /* what the driver sees */
    uint16_t    ext_mask;    /* pins hard-driven by an external circuit */
    uint16_t    ext_level;   /* level of those pins */
    uint16_t    float_level; /* what an undriven, un-pulled pin happens to read */
} fake_gpio_t;
```

A struct in RAM does not react to writes, so after each driver call the test calls
`fake_gpio_settle()`, which does what the hardware would have done: applies `BSRR` to `ODR`
(set wins) and clears it, then computes each pad's level from mode, output type, latch, pulls
and the external circuit, and stores the result in `IDR`. A test then reads like a
specification of the driver:

```c
/* examples/test_gpio_drv.c (excerpt) */
TEST(init_output_changes_only_its_own_fields)
{
    setup();
    EXPECT_EQ_INT(GPIO_OK, gpio_init(pa(5), &k_led_cfg));
    /* reset value 0xA8000000 (SWD pins in alternate mode) must survive; PA5 field = 01 */
    EXPECT_EQ_UINT(0xA8000400u, g_a.regs.MODER);
    /* ... the other registers of the port must be unchanged ... */
}
```

Be clear about what such tests prove: that the driver computes the register values *you
believe are correct*. The model was written from the same reference manual as the driver, so
shared misunderstandings pass, and nothing is proved about voltages or timing. Their value is
that they run in milliseconds on every build and catch the arithmetic mistakes that make up
most GPIO bugs (wrong shift, missing clear, wrong `AFR` half). Confirming the model against
silicon is a separate, one-time bench job.

A plain struct cannot notice the *order* of writes or reject a write to an unclocked port. For
that, register access goes through two functions (`mmio_read32`, `mmio_write32`) that a test
replaces with a recording model. The lab uses that style;
[firmware testing](../23-firmware-testing/README.md) compares the approaches.

## Worked example

Everything is in [`examples/`](examples/). The output is pasted from runs on Linux x86-64
(gcc 13.3), with `make`'s echoed compiler commands removed. Four steps: watch the
read-modify-write race lose an update, look at the instructions that make it possible,
compare the debouncers on one bouncing waveform, then run the driver's tests.

**Step 1 — the race, made deterministic.** `bsrr_vs_odr.c` models an interrupt arriving at a
chosen point by calling the "handler" there:

```c
/* examples/bsrr_vs_odr.c (excerpt) */
static void main_sets_pa5_rmw(fake_gpio_t *port, isr_fn interrupt_between_load_and_store)
{
    uint32_t tmp = port->regs.ODR;                 /* LDR  r3, [r2, #20]                     */
    if (interrupt_between_load_and_store != NULL) {
        interrupt_between_load_and_store(port);    /* <-- the interrupt is taken here         */
    }
    tmp |= 1u << 5;                                /* ORR  r3, r3, #32                        */
    port->regs.ODR = tmp;                          /* STR  r3, [r2, #20]  (stale copy + bit 5) */
}
```

```console
$ cd examples && make run
build/bsrr_vs_odr
ODR |= ..., interrupt after the statement:   ODR = 0x00A0  PA5=1 PA7=1  ok
ODR |= ..., interrupt between load and store: ODR = 0x0020  PA5=1 PA7=0  LOST UPDATE
BSRR = ..., interrupt after the statement:   ODR = 0x00A0  PA5=1 PA7=1  ok
BSRR = ..., interrupt just before the store: ODR = 0x00A0  PA5=1 PA7=1  ok
```

**Step 2 — the instructions.** The comments in step 1 are not guesses. `make disasm-rmw`
compiles both forms for Cortex-M4 at `-O1` and disassembles them (excerpt):

```console
$ make disasm-rmw
00000000 <set_with_odr>:
   0:	4a02      	ldr	r2, [pc, #8]	@ (c <set_with_odr+0xc>)
   2:	6953      	ldr	r3, [r2, #20]
   4:	f043 0320 	orr.w	r3, r3, #32
   8:	6153      	str	r3, [r2, #20]
   a:	4770      	bx	lr
   c:	40020000 	.word	0x40020000

00000010 <set_with_bsrr>:
  10:	4b01      	ldr	r3, [pc, #4]	@ (18 <set_with_bsrr+0x8>)
  12:	2220      	movs	r2, #32
  14:	619a      	str	r2, [r3, #24]
  16:	4770      	bx	lr
  18:	40020000 	.word	0x40020000
```

In `set_with_odr` the window is between the `ldr` at offset 2 (offset 20 = `0x14` = `ODR`) and
the `str` at offset 8. In `set_with_bsrr` the only access to the port is the single `str` to
offset 24 = `0x18` = `BSRR`.

**Step 3 — three debouncers, one waveform.** `bounce_wave.h` defines a synthetic 120 ms
recording, one sample per millisecond: a 2 ms noise spike at t = 10, a press at t = 30 that
bounces for 8 ms, a 1 ms dropout at t = 60, and a release at t = 80 that bounces for 7 ms.
It is hand-made, not measured. All three debouncers use a 10 ms setting:

```console
build/bounce_demo
one sample per column, 1 ms per sample, 120 ms total; '-' = closed, '_' = open
t (x10 ms)  0         1         2         3         4         5         6         7         8         9         0         1         
raw         __________--__________________-_--_-_-----------------------_-------------------_-__-___________________________________  presses=8  first at t=10 ms
lock-out    __________----------__________------------------------------__________----------________________________________________  presses=3  first at t=10 ms
integrator  _____________________________________________------------------------------------------------___________________________  presses=1  first at t=45 ms
fsm         ______________________________________________------------------------------------------------__________________________  presses=1  first at t=46 ms
truth: the button was pressed once, starting at t=30 ms
```

The raw signal has eight rising edges. The lock-out debouncer reports the real press with zero
delay, but also turns the 2 ms spike into a 10 ms "press" and the 1 ms dropout into a release
and a second press: three presses. The integrator and the state machine each report exactly
one, 15–16 ms after first contact. They differ by one sample because the integrator kept two
counts of credit from the bounce, while the state machine restarted from zero after the last
open sample. Which trade is right depends on the input: zero latency matters for a game
controller, immunity to spikes on a factory floor.

**Step 4 — the driver's tests.** On the host:

```console
$ make test
build/test_gpio_drv
[   ok   ] clock_enable_sets_one_bit_and_keeps_the_rest
[   ok   ] init_output_changes_only_its_own_fields
[   ok   ] init_clears_the_old_field_before_setting_the_new_one
[   ok   ] init_alternate_on_a_low_pin_uses_afrl
[   ok   ] init_alternate_on_a_high_pin_uses_afrh
[   ok   ] init_rejects_bad_arguments_without_writing
[   ok   ] write_is_a_single_store_to_bsrr
[   ok   ] bsrr_set_wins_over_reset_in_the_model
[   ok   ] output_level_can_be_latched_before_the_pin_becomes_an_output
[   ok   ] toggle_inverts_only_its_pin
[   ok   ] read_returns_the_pad_not_the_latch
[   ok   ] floating_input_reads_noise_until_a_pull_is_enabled
[   ok   ] analog_mode_reads_zero
[   ok   ] push_pull_against_an_external_driver_is_flagged_as_a_short
14 tests, 53 checks, 0 failed checks, 0 failed tests
build/test_debounce
```

(followed by twelve debouncer tests ending in `12 tests, 43 checks, 0 failed checks, 0 failed
tests`). The same commands pass with `make CC=clang` and with `make SAN=1`.

Finally the same `gpio_drv.c`, cross-compiled for Cortex-M4 and run under QEMU's
`netduinoplus2` machine through the kit in
[`firmware-labs/common/qemu-stm32f4`](../../../firmware-labs/common/qemu-stm32f4/README.md).
Part 1 runs the driver against a register block in RAM and checks the results: a real test of
the Thumb-2 build. Part 2 points the same driver at the real GPIOA address and prints what
reads back:

```console
$ make qemu-test
part 1: driver against a RAM register block
  BSRR after gpio_write(1) = 0x00000020  ok
  BSRR after gpio_write(0) = 0x00200000  ok
  MODER after gpio_init    = 0xA8000400  ok
  OTYPER                   = 0x00000000  ok
part 2: same driver against GPIOA at 0x40020000
  MODER reads 0x00000000   (expected on silicon: 0xA80004A0)
  ODR   reads 0x00000000   (expected on silicon: 0x00000020)
  -> this machine discards GPIO writes (QEMU does not model the port)
RESULT: PASS (part 1)
```

The zeros in part 2 are QEMU's missing port model, not a driver bug, and the reason this
chapter tests register effects on the host. The "expected on silicon" values are derived from
RM0390's reset value plus the writes made (PA2/PA3 alternate for the console, PA5 output) and
have not been confirmed on a board. That build also compiles `qemu/cmsis_check.c`: 34
`_Static_assert`s comparing this chapter's register definitions with ST's `stm32f446xx.h`.

## Common mistakes

**1. The port's clock was never enabled.**
*Symptom*: writes to GPIO registers have no effect and the whole port typically reads 0 in the
debugger. *Cause*: the port's bit in `RCC_AHB1ENR` is 0. *Fix*: enable the clock, read the
register back, then configure. *Catch it earlier*: enable clocks in the same function that
configures pins, and test against a model that discards writes to an unclocked port (the
lab's does).

**2. Setting a field with `|=` without clearing it.**
*Symptom*: works after power-on, fails after a soft restart or behind a bootloader. *Cause*:
`MODER |= 1u << 10` assumes the field was `00`; OR-ing into `10` gives `11`. *Fix*:
clear-then-set, always. *Catch it earlier*: a unit test that pre-loads the field with ones.

**3. Using the pin number as the bit position in a 2-bit or 4-bit register.**
*Symptom*: a different pin changes role; often the debug UART on PA2 stops after "configuring
PA5". *Cause*: `1u << 5` in `MODER` is half of pin 2's field; pin 5's field starts at bit 10.
*Fix*: compute shifts in one helper (`2u * pin`, `4u * (pin & 7u)`). *Catch it earlier*: tests
that compare the *whole* register value.

**4. Overwriting `GPIOA->MODER` and losing the debugger.**
*Symptom*: the program runs once; afterwards the probe cannot connect. *Cause*:
`GPIOA->MODER = 0x00000400;` turned PA13/PA14 (SWDIO/SWCLK) into inputs. *Fix*: change fields,
never assign whole configuration registers; recover by connecting "under reset" and erasing.
*Catch it earlier*: tests that start from the real reset value `0xA800 0000`.

**5. `ODR |=`, `ODR &=` or `ODR ^=` on a port shared with an interrupt handler.**
*Symptom*: once in a long while a pin is left in the wrong state; adding debug output makes it
vanish. *Cause*: the race of section 3. *Fix*: `BSRR` for set and reset; read `ODR`, write
`BSRR` for toggle. *Catch it earlier*: `grep` for `ODR` on the left of a compound assignment;
a mock that counts writes to `ODR`.

**6. A floating or un-debounced input.**
*Symptom*: a button "presses itself" when a hand or probe comes near, or one press counts
several times. *Cause*: no pull resistor, so the pin reads stored charge; or raw contact
bounce is being counted. *Fix*: a pull matching the switch wiring, and a debouncer with a
confirmation time longer than the measured bounce. *Catch it earlier*: for every input ask
"what defines this level when nothing drives it?", and test the logic with a bouncing
waveform rather than clean steps.

**7. A load that switches on by itself during reset.**
*Symptom*: a relay clicks or a motor twitches at power-on or while flashing. *Cause*: the pin
floats until configured and the transistor's gate drifts; or firmware switched `MODER` to
output before setting the latch. *Fix*: a board resistor holding the inactive level; latch
first, `MODER` last. *Catch it earlier*: review the schematic with the MCU "removed".

**8. Alternate function selected in `MODER` but not in `AFR`.**
*Symptom*: the peripheral's registers look right but the pin is silent. *Cause*: `AFR` still
holds AF0, the number went into `AFR[0]` for a pin above 7, or it came from another chip's
table. *Fix*: look the pin up in *this* part's table; index with `AFR[pin >> 3]`. *Catch it
earlier*: keep pin, signal and AF number in one source table that names the datasheet table.

**9. Reading `ODR` to learn the state of the wire.**
*Symptom*: code believes an open-drain line is high while the bus is stuck low. *Cause*: `ODR`
is the latch; only `IDR` reflects the pad. *Fix*: read `IDR`. *Catch it earlier*: a model test
in which an external device holds the line low while the latch is 1.

## In industry

- **Vendor HALs use exactly these registers.** ST's `HAL_GPIO_WritePin` writes `BSRR`; recent
  versions of `HAL_GPIO_TogglePin` read `ODR` and write `BSRR`. Reading
  `stm32f4xx_hal_gpio.c` (STM32CubeF4 package) after this chapter is a good self-check.
- **Pin configuration is data.** In Zephyr a board's pins are described in devicetree
  (`gpios = <&gpioa 5 GPIO_ACTIVE_HIGH>;`, `pinctrl` nodes); application code asks for "the
  LED", and active-low wiring lives in the board description. Linux does the same with its
  pinctrl and GPIO subsystems, exposed to user space through `libgpiod` (`gpioget`,
  `gpioset`). The lab's pin table is a small version of that idea.
- **Pin planning is a review item.** Before a schematic is released someone checks every
  signal against the alternate function table, the reset state of every control line, 5 V
  tolerance and total pin current. STM32CubeMX's pinout view helps; the review is a human
  reading tables.
- **Debugging is done with instruments.** A logic analyzer (sigrok/PulseView with an
  inexpensive probe, or a commercial unit) shows start-up glitches and bounce that no `printf`
  will. A spare GPIO toggled around a section of code is the standard way to time it.
- **Robust products lock and re-check configuration** (`LCKR`, periodic comparison of
  configuration registers with their intended values) where a wrong pin state is a hazard,
  and choose the lowest workable `OSPEEDR` because radiated-emission tests punish fast edges.

## Reading the documentation

Four documents answer four different questions. Find them by number on st.com.

**RM0390 (reference manual) — "what do the bits do?"** Chapter *General-purpose I/Os (GPIO)*.
Read *GPIO functional description* once end to end: it has a subsection and a figure per
configuration (input, output, alternate function, analog) showing which blocks of section 1
are active. Then *GPIO registers*: one page per register, with the reset value under the title
(note the separate values for ports A and B) and the access type of each bit (`rw`, `r`,
`w`). The *register map* table that closes the chapter is what you keep open while writing a
driver. The clock enable is in *Reset and clock control (RCC)*, register *RCC AHB1 peripheral
clock enable register (RCC_AHB1ENR)*; EXTI routing is split between *System configuration
controller (SYSCFG)* and *Interrupts and events*.

**DS10693 (datasheet) — "which pin, how many volts, how many milliamps?"**
- *Pinouts and pin description*: the pin definition table gives each pin's number per package,
  its *I/O structure* (the legend above the table explains `FT` and the other codes), its
  alternate and additional (analog) functions. Read the numbered footnotes.
- The *alternate function* table that follows: rows are pins, columns AF0–AF15. Search the
  PDF for the signal name (`USART2_TX`) and read off pin and column.
- *Electrical characteristics → Absolute maximum ratings*, and *→ Operating conditions → I/O
  port characteristics* (static, output voltage, AC). Always read the *conditions* column and
  the footnotes; the restrictions on summed currents live there.

**UM1724 (Nucleo-64 user manual) — "what is the pin connected to?"** The sections on LEDs and
push-buttons give LD2 on PA5 and B1 on PC13; the schematics at the end show the resistors and
capacitors around them, and the solder-bridge table shows what else shares a pin. Confirm a
pin's wiring in the schematic before writing its configuration.

**The CMSIS device header — "what is it called in code?"**
`third_party/cmsis/device-stm32f4/stm32f446xx.h` is machine-readable RM0390. Useful searches:
`grep -n -B 14 "} GPIO_TypeDef"`, `grep -n "define GPIOA_BASE"`, `grep -n "GPIO_BSRR_BR5"`,
`grep -n "RCC_AHB1ENR_GPIO"`. Each field has `_Pos` and `_Msk` macros. The header also carries
legacy aliases (`GPIO_MODER_MODER5` and `GPIO_MODER_MODE5` are the same bits), so a name found
on the web may be an older spelling of one you know.

ST's application note AN4899 explains the pad structures (including the 5 V-tolerant ones) and
unused-pin handling in more depth than the reference manual.

## Practical lab

In [`lab.md`](lab.md) you write three things against a register model that enforces the rules
of this chapter: a table-driven pin configuration function that must enable clocks first,
preserve the debug pins and never glitch an output; a timestamp-based button debouncer of your
own design; and the ten lines that connect them into "one press, one toggle" on the Nucleo's
LD2 and B1. `make test` in `lab/` fails on the skeleton and passes when your code meets every
requirement. An optional appendix covers the real board and is marked as not physically
validated.

## Exercises

Twelve exercises, from register arithmetic to a pin plan for a small board, are in
[`exercises.md`](exercises.md). Worked solutions are kept separately in `solutions/` (text in
`solutions/solutions.md`, compiled sources next to it); attempt each exercise before opening
that directory.

## Knowledge check

[`quiz.yaml`](quiz.yaml) has 14 questions; run `eng quiz tb-4-04-gpio`. The spaced-repetition
deck is [`flashcards.yaml`](flashcards.yaml).

## Interview questions

Model answers are in [`interview.yaml`](interview.yaml).

1. What is the difference between push-pull and open-drain outputs, and when would you choose
   each?
2. On an STM32, why would you set a pin through `BSRR` rather than `GPIOx->ODR |= mask`?
3. Walk me through everything that has to happen, from reset, to blink an LED on PA5 without a
   vendor library.
4. A button connected to a GPIO sometimes registers two or three presses. What is happening
   and how do you fix it?
5. What is a floating input, why is it a problem, and what state are an STM32's pins in right
   after reset?
6. You need to switch a 12 V relay from a 3.3 V microcontroller. Sketch the circuit and
   explain each part.
7. A UART is configured correctly as far as you can tell, but nothing comes out of the TX pin.
   What do you check on the GPIO side?
8. How would you design and unit-test a GPIO driver so that most of it can be verified without
   hardware?

## Summary

- A pin is a pad surrounded by fixed circuits: two output transistors, a Schmitt-trigger
  input, two pull resistors, protection diodes, an analog switch and a multiplexer to the
  peripherals. Each GPIO register bit switches one of them.
- `MODER` chooses the role, `OTYPER` the output stage, `OSPEEDR` the edge rate, `PUPDR` the
  pulls, `AFR` the peripheral: 2, 1, 2, 2 and 4 bits per pin. Enable the port's clock first;
  change fields with clear-then-set.
- `IDR` is the wire; `ODR` is what you asked for. Set and reset pins with one write to `BSRR`:
  a read-modify-write of `ODR` can silently undo an interrupt handler's change.
- Push-pull drives both levels; open-drain only pulls low, which lets wires be shared and
  level-shifted.
- Limits live in the datasheet. Absolute maximum ratings are survival limits; I/O
  characteristics are guarantees under stated conditions; the total current budget is smaller
  than the per-pin limit suggests; 5 V tolerance is per pin and conditional.
- An LED needs $R = (V_{OH} - V_F)/I$; anything heavier or inductive needs a transistor and a
  flyback diode.
- Inputs need a defined idle level. Contacts bounce for milliseconds: debounce by time, by
  integration or with a state machine, and test with bouncing waveforms.
- Pins float from power-on until configured: the board must hold critical signals safe, and
  firmware sets the latch before `MODER`. Use the slowest adequate output speed and give
  unused pins a defined state.
- A driver that receives its register block as a parameter can be tested on a PC against a
  model. Such tests check register arithmetic and ordering, not electricity.

## References

- STMicroelectronics, **RM0390**, *STM32F446xx advanced Arm-based 32-bit MCUs* reference
  manual: chapters "General-purpose I/Os (GPIO)", "Reset and clock control (RCC)", "System
  configuration controller (SYSCFG)", "Interrupts and events". Source of the encodings, reset
  values and lock sequence used here.
- STMicroelectronics, **DS10693**, *STM32F446xC/E* datasheet: "Pinouts and pin description",
  "Absolute maximum ratings", "I/O port characteristics". No numeric limit in this chapter was
  copied from it. Product page:
  <https://www.st.com/en/microcontrollers-microprocessors/stm32f446re.html>
- STMicroelectronics, **UM1724**, *STM32 Nucleo-64 boards (MB1136)* user manual. LD2/PA5 and
  B1/PC13 are from it; that B1 is active-low with an on-board pull-up was not re-checked
  against the schematic (unverified).
- STMicroelectronics, **AN4899**, application note on STM32 GPIO configuration for hardware
  settings and low-power consumption (title from memory; find it by number).
- `third_party/cmsis/device-stm32f4/stm32f446xx.h`, the CMSIS device header; compared with this
  chapter's definitions at compile time by `examples/qemu/cmsis_check.c`.
- STMicroelectronics, STM32CubeF4 package, `stm32f4xx_hal_gpio.c`:
  <https://github.com/STMicroelectronics/STM32CubeF4>
- Joseph Yiu, *The Definitive Guide to ARM Cortex-M3 and Cortex-M4 Processors*, 3rd ed.:
  exception entry (background for section 3).
- Elecia White, *Making Embedded Systems*, 2nd ed.: inputs, outputs, debouncing, bring-up.
- Paul Horowitz and Winfield Hill, *The Art of Electronics*, 3rd ed.: logic levels, noise
  margins, switch bounce, driving loads from logic.
- Howard Johnson and Martin Graham, *High-Speed Digital Design*, chapter 1: knee frequency.
- Jack Ganssle, "A Guide to Debouncing": measurements of real switch bounce (cited by title).
- Zephyr Project documentation, GPIO and pin control: <https://docs.zephyrproject.org/>

