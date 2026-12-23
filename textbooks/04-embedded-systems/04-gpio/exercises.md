---
id: tb-4-04-gpio-exercises
title: "GPIO — exercises"
type: doc
domain: embedded
tags: [gpio, exercises]
status: draft
updated: 2026-12-22
---

# 4.04 — GPIO: exercises

Work on paper or in your own files first. Worked solutions are in `solutions/`; open them only
after you have written an answer of your own. Stars show difficulty (one to four). Where an
exercise needs the datasheet (DS10693) or the reference manual (RM0390), fetch it from st.com and
write down the section you used.

## Exercise 1 — Three devices, one wire ★ (concept)

Three microcontrollers share one "something needs attention" line with a single resistor to 3.3 V.
Any of them must be able to signal by making the line low.

1. Which output type must each use, and what does each write to `ODR` to signal and to stop
   signalling?
2. A colleague configures one of the three as push-pull. Describe precisely what happens when it
   is idle and another device signals.
3. A device's own `ODR` bit says "released". Can it conclude the line is high? Which register
   answers that, and in which `MODER` setting would that register be useless?

## Exercise 2 — Register arithmetic ★ (analysis)

Starting from the **reset values** of port B, configure:

- PB0: push-pull output, low speed, no pull;
- PB8 and PB9: alternate function 4, open-drain, medium speed, pull-up.

Give the final 32-bit values of `MODER`, `OTYPER`, `OSPEEDR`, `PUPDR`, `AFR[0]` and `AFR[1]`, and
the bit you set in `RCC_AHB1ENR`. Look up port B's reset values in RM0390; they are not all zero.

## Exercise 3 — Predict the output ★★ (predict)

`show(x)` writes `x` to `GPIOC->BSRR` and then reports `ODR` and the value read back from `BSRR`.
Before the first call `ODR` is `0x00F0`, and nothing else touches the port.

```c
show(0x00FF000Fu);   /* A */
show(0x00010001u);   /* B */
show(0x80008000u);   /* C */
show(0x00000000u);   /* D */
show(0xFFFF0000u);   /* E */
```

Write both reported values after each line, and for each line the rule you applied.

## Exercise 4 — Eight indicators ★★ (analysis)

A board drives eight green LEDs from eight pins, each LED to ground through a resistor. Take
$V_{DD} = 3.3\ \text{V}$, a pin drop of $0.3\ \text{V}$ when driving high, $V_F = 2.2\ \text{V}$
and a target of at most about $3\ \text{mA}$ per LED.

1. Choose a standard (E24) resistor and compute the actual current per LED, the total, and the
   power in one resistor.
2. Which datasheet quantities must you compare these with before approving the design? Name the
   table for each. Include the case where the same chip already drives other loads.
3. The buyer substitutes blue LEDs with $V_F$ anywhere from $2.8$ to $3.2\ \text{V}$. What
   happens, and what would you change in the circuit?

## Exercise 5 — The silent board ★★ (debugging)

The LED never lights, the serial console on USART2 (PA2/PA3) is silent, and after flashing this
once the debug probe can no longer attach normally. Find every defect, explain which symptom each
one contributes to, and rewrite the function. Also say how you would get the probe back.

```c
void led_and_uart_pins_init(void)
{
    GPIOA->MODER |= 1u << 5;                       /* PA5 output */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    GPIOA->MODER = (2u << 4) | (2u << 6);          /* PA2, PA3 alternate function */
    GPIOA->AFR[1] |= (7u << 8) | (7u << 12);       /* AF7 = USART2 */
    GPIOA->ODR |= 1u << 5;                         /* LED on */
}
```

## Exercise 6 — Every interleaving ★★ (analysis)

`ODR` of port A starts at `0x0020`. The main loop executes `GPIOA->ODR &= ~(1u << 5);` while an
interrupt, which fires exactly once, executes `GPIOA->ODR ^= (1u << 7);`. `ODR` is
declared `volatile`.

1. Treat each statement as load, modify, store. For every place where the interrupt can arrive,
   give the final value of `ODR`. Which results are wrong?
2. Can the main loop's update ever be the one that is lost? Why?
3. Give two different repairs and state what each costs. What does each do if the interrupt
   handler is left unchanged?

## Exercise 7 — How big a pull-up? ★★ (analysis)

An open-drain line has $100\ \text{pF}$ of capacitance and $V_{DD} = 3.3\ \text{V}$.

1. The only pull-up is an internal one, assumed $40\ \text{k}\Omega$. How long after release does
   the line reach $0.7\,V_{DD}$?
2. The line is I²C SCL at 400 kHz. The I²C specification (NXP UM10204) limits the rise time,
   measured from $0.3\,V_{DD}$ to $0.7\,V_{DD}$, to $300\ \text{ns}$ in fast mode. What is the
   largest resistor that meets this?
3. What sets the *smallest* resistor? Compute it for a required sink current of at most
   $3\ \text{mA}$ with the low level at $0.4\ \text{V}$.

## Exercise 8 — Several pins in one instant ★★★ (implementation)

A 4-bit value on PB4–PB7 feeds external logic that must never see an intermediate pattern.
Implement

```c
void gpio_port_write_masked(gpio_regs_t *port, uint16_t mask, uint16_t value);
```

which makes the latches selected by `mask` equal to the corresponding bits of `value` and leaves
all other latches alone. All selected pins must change in the same clock cycle, and the function
must be safe to call while an interrupt handler drives other pins of the same port. Test it on the
PC against `examples/gpio_fake.c`, including: value bits outside the mask, an empty mask and a
full mask.

## Exercise 9 — A debouncer in one variable ★★★ (implementation)

Implement

```c
bool hist_press_event(uint16_t *hist, bool raw_closed);
```

called at a fixed period, with `*hist` starting at 0 and being the **only** state. It returns
`true` exactly once per press, on the call that delivers the twelfth consecutive closed sample
after an open one, however long the button is then held. Runs of eleven or fewer closed samples
never fire. Write tests with bouncing sample strings. Then find an input for which the result
differs from what the integrator of section 6 would report, and say whether that matters.

## Exercise 10 — Safe from the first microsecond ★★★ (design)

A board has a solenoid valve switched by an N-channel MOSFET on PB7 (high = valve open) and a
flash chip with an active-low chip select on PB6. A first prototype's firmware does this:

```c
gpio_init(cs, &output_cfg);       /* switches MODER to output */
gpio_write(cs, true);             /* then deselect */
```

1. Draw the voltage on PB6 and PB7 from power-on to the end of initialisation, in the prototype.
   Which intervals are dangerous, and roughly what determines how long each lasts?
2. Specify the parts the **board** needs, and the exact order of register writes the **firmware**
   needs. Justify each item.
3. Why is neither the board fix nor the firmware fix sufficient alone?
4. Describe a host test that would have caught the firmware defect. A test that only checks final
   register values will not do; explain why.

## Exercise 11 — Lock it ★★★★ (implementation)

Read the description of `GPIOx_LCKR` in RM0390. Implement

```c
typedef struct {
    void     (*write)(void *ctx, uint32_t value);
    uint32_t (*read)(void *ctx);
    void      *ctx;
} lckr_ops_t;

bool gpio_lock(const lckr_ops_t *lckr, uint16_t pins);   /* true: the lock is active */
```

plus a host model of the hardware's sequence detector that sits behind `write` and `read`, and
tests that show: the correct sequence locks; a changed pin mask aborts; an incomplete sequence does
not lock; a locked port ignores further writes; after an abort the sequence can be retried. State
what a caller must guarantee about interrupts, and what your tests do **not** prove.

## Exercise 12 — A pin plan ★★★★ (design)

Plan the pins of an STM32F446RE sensor node on a Nucleo-64 board. It needs, all at the same time:

- the debug port (SWDIO, SWCLK) and the virtual COM port (USART2);
- the on-board LED and button;
- one I²C bus, one SPI bus with a software chip select, one CAN interface to an external
  transceiver;
- one PWM output from a timer, one analog input, and one "sensor data ready" interrupt input.

Produce a table: signal, pin, mode, output type, pull, speed, AF number, initial level, and what
the board must provide while the pin still floats. Take every AF number from the alternate
function table in DS10693. State each conflict you hit and how you resolved it (at least one is
waiting for you near the LED). Finish with your policy for the unused pins.
