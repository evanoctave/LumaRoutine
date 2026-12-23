---
id: ip-mock-02-onsite-peripherals
title: "Embedded on-site technical A: registers, interrupts, timers, DMA"
type: guide
domain: career
tags: [interview, mock-interview, technical-on-site]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: "rendered from the YAML pack by mock_interview.py; content not reviewed by an interviewer"
updated: 2026-12-23
---

# Embedded on-site technical A: registers, interrupts, timers, DMA

> Interviewer copy: contains what strong answers show. Candidates practising alone should use `mock_interview.py run` instead of reading this page.

Depth on the peripheral level of a Cortex-M microcontroller, ending in a driver-shaped coding task.

Format: technical on-site. Length: 60 minutes. Source of truth: [mock-02-onsite-peripherals.yaml](mock-02-onsite-peripherals.yaml) (edit that, then run `render`).

Prepare with chapters: `tb-4-03-memory-mapped-io-and-registers`, `tb-4-04-gpio`, `tb-4-05-interrupts-and-exceptions`, `tb-4-06-timers-and-pwm`, `tb-4-08-dma`.

## Candidate brief

One hour. Whiteboard or plain editor. Assume a 32-bit Cortex-M part; you may invent register
names if you say what each bit does.

## Interviewer setup

The interviewer does not need the reference manual: score the reasoning, not register names.

## Script

### Warm-up (minute 0 to 8)

Say: "Let us start with a pin."

**q1** (`embedded`, bank id `iq-tb-4-04-gpio-03`)

From reset, what has to happen to blink an LED on a GPIO pin with no vendor library?

Strong answer shows:

- Enable the port clock, configure the mode, write the output through a set/reset register, delay with a timer or counted loop
- Knows that an unclocked peripheral ignores writes

Probes:

- All registers read as zero and writes do nothing. First guess?

### Registers and interrupts (minute 8 to 25)

Say: "Now concurrency between the main loop and hardware."

**q2** (`embedded`, bank id `iq-tb-4-03-memory-mapped-io-and-registers-03`)

A status register has write-1-to-clear flags. What is wrong with REG |= FLAG?

Strong answer shows:

- Read-modify-write writes back every flag that reads as 1, clearing them all
- Write only the bit to be cleared: REG = FLAG

Probes:

- How would a lost interrupt show up, and how would you catch it?

**q3** (`embedded`, bank id `iq-tb-4-03-memory-mapped-io-and-registers-04`)

The main loop toggles one pin with PORT->ODR ^= (1 << 5) while an ISR changes another pin on the same port. What can go wrong?

Strong answer shows:

- The ISR can run between the read and the write, and its change is overwritten
- Fix with the set/reset register, or a short critical section

Probes:

- Write the critical section so that it nests correctly.

**q4** (`embedded`)

What does a Cortex-M do between an interrupt request and the first instruction of your handler, and how does it get back?

Strong answer shows:

- Hardware stacks R0-R3, R12, LR, PC and xPSR (plus FP state if in use)
- Fetches the handler address from the vector table, puts EXC_RETURN in LR
- That is why a handler can be a plain C function

Probes:

- What is tail-chaining?
- Two pending interrupts have equal priority. Which runs first?

### Timers and DMA (minute 25 to 40)

Say: "A timer question with numbers. Talk through the arithmetic."

**q5** (`embedded`)

A timer is clocked at 84 MHz. Choose a prescaler and period for a 20 kHz PWM, and state the duty resolution.

Strong answer shows:

- 84 MHz / 20 kHz = 4200 counts: prescaler divides by 1, period register 4199
- 4200 duty steps, about 12 bits
- Remembers the minus one in both registers

Probes:

- Why 20 kHz for a motor?
- What happens if you change the period while it runs?

**q6** (`embedded`)

You sample an ADC at 100 kHz. Why use DMA, and how do you know which half of the buffer is safe to read?

Strong answer shows:

- An interrupt per sample costs entry and exit 100000 times a second
- Circular mode with half-transfer and transfer-complete interrupts, or double buffering
- Processing one half must finish before DMA wraps back into it

Probes:

- What changes on a part with a data cache?

### Coding (minute 40 to 55)

Say: "Write a ring buffer for bytes, filled by a receive ISR and drained by the main loop."

**q7** (`firmware-design`)

Write `int rb_put(rb_t *r, uint8_t b)` and `int rb_get(rb_t *r, uint8_t *out)` for a
single-producer (ISR), single-consumer (main loop) byte queue. No malloc.

Strong answer shows:

- Each index written by exactly one side
- Full and empty distinguished (free-running indices or one spare slot)
- Stores data before publishing the index; mentions volatile or atomics
- Counts overflow instead of silently overwriting

Probes:

- What breaks with two producers?
- Which test would catch an index wrap bug?

### Wrap-up (minute 55 to 60)

Say: "Questions for me?"

**q8** (`behavioral`)

What would you check first if your queue lost bytes on real hardware?

Strong answer shows:

- UART overrun flag, overflow counter, ISR latency, interrupts disabled too long

## Scoring sheet

Score 1 to 5. Result = sum of (weight x score / 5).

| Criterion | Weight | 5 looks like | 1 looks like | Score |
|---|---|---|---|---|
| Register-level reasoning | 25 | Predicts what the hardware sees | Treats registers as variables | |
| Interrupt and concurrency safety | 30 | Finds races unprompted and fixes them minimally | Adds volatile and stops | |
| Coding | 30 | Correct, edge cases tested aloud | Off-by-one, no testing | |
| Communication | 15 | States assumptions before solving | Silent for long stretches | |

## Debrief template

- Date, mode (friend or recorded), interviewer:
- Weighted result:
- Best moment:
- Weakest answer, and the correct answer in your own words:
- Which race did you miss, and what question would have exposed it?
- Redo the ring buffer from memory tomorrow: did full and empty still hold?
- Chapter or lab to revisit, with a date:
