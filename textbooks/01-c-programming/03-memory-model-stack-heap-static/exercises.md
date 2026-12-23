---
id: tb-1-03-memory-model-stack-heap-static-exercises
title: "Exercises — The memory model: stack, heap and static storage"
type: doc
domain: c
tags: [exercises, memory-model, stack, static-storage]
updated: 2026-12-22
---

# Exercises — 1.03 The memory model: stack, heap and static storage

Twelve exercises. Stars mark difficulty: ★ recall and direct application, ★★ needs a
calculation or a short program, ★★★ needs design judgement or a careful implementation,
★★★★ open-ended or systems-level.

Rules of engagement: write your answer down (paper or a file) *before* you check it. For
"predict" exercises, commit to an output and only then compile. Worked solutions are in the
`solutions/` directory of this chapter and are deliberately not linked from here.

Unless an exercise says otherwise, the microcontroller target is the one from the chapter's
worked example: a Cortex-M3, flash at `0x00000000`, RAM at `0x20000000`, the linker script
`examples/mcu/link.ld`, and the baseline `size` report

```text
   text    data     bss     dec     hex filename
   2668       4    1108    3780     ec4 demo.elf
```

---

## 1. Classify every object ★ (concept)

For each lettered item give: storage duration, linkage, the section or region it occupies
on the microcontroller target, and whether it consumes flash, RAM, both, or neither.

```c
#include <stdint.h>
#include <stdlib.h>

uint32_t sample_rate_hz = 48000;               /* A */
static uint16_t adc_raw[256];                  /* B */
const uint8_t fw_version[3] = {1, 4, 2};       /* C */
static const char *mode_name = "idle";         /* D: the pointer   E: the characters */
extern volatile uint32_t tick_ms;              /* F: this line itself */

int32_t average(const uint16_t *v, int n)      /* G: the function  H: the parameter n */
{
    static uint32_t calls;                     /* I */
    int32_t sum = 0;                           /* J */
    uint8_t *scratch = malloc(16);             /* K: the pointer   L: the 16 bytes */
    const int32_t bias = 3;                    /* M */

    /* ... */
    free(scratch);
    calls++;
    return (n > 0) ? sum / n + bias : 0;
}
```

## 2. Predict the output ★ (predict-the-output)

Without compiling, write the exact output of this program. Then explain in one sentence
each why lines 2 and 3 of the output differ from line 1 or not.

```c
#include <stdio.h>

static int counter(void)
{
    static int n = 10;
    int m = 10;

    n += 5;
    m += 5;
    return n + m;
}

int main(void)
{
    int a = counter();
    int b = counter();
    int c = counter();

    printf("%d\n%d\n%d\n", a, b, c);
    return 0;
}
```

Follow-up: would the output change if the three calls were written directly as arguments,
`printf("%d\n%d\n%d\n", counter(), counter(), counter());`? Is the answer the same for
every conforming compiler?

## 3. What moves in the `size` report? ★★ (analysis)

Starting from the baseline report above, each change below is made *on its own* (not
cumulatively), and the new object is used so that the linker keeps it. For each, give the
new `text`, `data` and `bss` values, the change in flash bytes programmed, and the change
in static RAM. Ignore alignment padding.

- (a) add `static uint8_t log_buffer[2048];` at file scope
- (b) add `static uint8_t lut[2048] = {1};` at file scope
- (c) add `static const uint8_t lut[2048] = {1};` at file scope
- (d) add `uint8_t tmp[2048];` as a local in `main`, written and read there
- (e) change `_stack_size` in the linker script from 1024 to 2048

Then answer: which of (a)–(e) make the programmed flash image larger, and which one is
invisible in the `data` and `bss` columns and costs no flash to speak of, yet breaks the
program?

## 4. The label that sometimes works ★★ (debugging, implementation)

A colleague reports that this function "works on my machine but prints rubbish in the
release build":

```c
const char *make_label(int id)
{
    char label[24];
    snprintf(label, sizeof label, "sensor-%d", id);
    return label;
}
```

1. State precisely which rule of C is broken and at which point in time the returned
   pointer stops being usable.
2. Explain mechanically why `puts(make_label(3));` can print `sensor-3` anyway.
3. Give three different correct designs. For each: who owns the bytes, how long they live,
   and one situation in which you would reject that design.
4. Implement the design you would choose for firmware, with a signature that lets the
   caller detect truncation, and write a small test `main` for it.

## 5. How deep can it go? ★★ (analysis, numeric)

1. A recursive function on Linux x86-64 has a frame of 1,088 bytes. The stack limit is
   8 MiB. What is the largest recursion depth that could possibly fit? The chapter's
   debugger run crashed entering frame 7,697. Give two concrete reasons the real number is
   lower than your bound.
2. On the microcontroller target the stack is 1,024 bytes, the frames on the path that
   leads into the recursion total 48 bytes, and one recursive frame is 32 bytes. What is
   the deepest recursion that fits?
3. Now a timer interrupt may fire at any moment. Exception entry pushes 32 bytes, up to 4
   bytes of alignment padding may be added, and the handler's own call chain needs 72
   bytes. What is the deepest recursion that is safe now?
4. For part 3, how many bytes of margin remain at that depth, and would you ship it?
   Justify the answer in two sentences.

## 6. One buffer, two results ★★ (predict-the-output, debugging)

```c
static const char *ip_str(uint32_t ip)
{
    static char text[16];
    snprintf(text, sizeof text, "%u.%u.%u.%u",
             (unsigned)(ip >> 24) & 0xFFu, (unsigned)(ip >> 16) & 0xFFu,
             (unsigned)(ip >> 8) & 0xFFu, (unsigned)ip & 0xFFu);
    return text;
}

/* ... */
printf("%s -> %s\n", ip_str(0xC0000201u), ip_str(0xC00002FEu));
```

1. List every output a conforming implementation may produce for the `printf` line, and
   say which language rule makes more than one possible.
2. Is there undefined behaviour here? Is any pointer dangling?
3. This function is later called from an interrupt handler as well as from the main loop.
   Describe a concrete failure sequence.
4. Redesign the interface so that none of these problems can occur, and implement it.

## 7. A recursion that refuses ★★★ (implementation)

Write `long bracket_depth(const char *text, size_t stack_budget, size_t *worst_seen)`.

Requirements:

- `text` consists of `[` and `]`. Return the maximum nesting depth if the brackets are
  balanced (`""` → 0, `"[]"` → 1, `"[][[]][]"` → 2), and `-1` if they are not or if any
  other character appears.
- The parser must be recursive: one level of recursion per level of nesting.
- It must never use more than about `stack_budget` bytes of stack below its entry point,
  measured from real addresses at run time. If the input would need more, return `-2`
  instead of crashing. "About" means: an overshoot of at most one frame is acceptable.
- No undefined behaviour: do not compare or subtract pointers to different objects.
- It must behave correctly whichever way the stack grows.
- If `worst_seen` is not `NULL`, store the largest stack distance actually reached.

Demonstrate it with an input nested one million levels deep and a budget of 64 KiB.
State one reason the measured distance is not the same thing as the true stack use, and
one build configuration in which the technique stops working altogether.

## 8. Read the image ★★★ (analysis)

Use only the `objdump -h` table, the linker-symbol values and the object addresses printed
in the chapter's worked example, Part 2.

1. How many bytes does the programmer write to flash, and what is the highest flash
   address used?
2. Exactly which address ranges does `Reset_Handler` read from and write to in its copy
   loop, and how many bytes does the zero loop clear?
3. `g_rx_buffer` is enlarged from 64 to 4,096 bytes. What are the new values of `_ebss`,
   `_sstack` and `_estack`? Does flash usage change? Does the `.data` load address change?
4. The demo's overflow exceeded the stack by 48 bytes. List precisely which bytes of
   which objects were overwritten, as address ranges.
5. Why did the corruption show the value `0xa5a5a5a5` rather than a return address?
6. Propose a change to the linker script that turns this silent corruption into an
   immediate fault, and say what kind of fault and why it happens.

## 9. From globals to a module ★★★ (design, implementation)

A firmware code base has this in a header that 40 files include:

```c
extern uint32_t g_uptime_ms;        /* incremented by the timer interrupt        */
extern int      g_status;           /* 0 = ok, 1 = warning, 2 = fault            */
extern char     g_status_msg[32];   /* text describing the most recent problem   */
```

Bugs observed in the field: `g_status` has been found holding the value 7; a warning
overwrote the message of an earlier fault; a unit test passes alone and fails when run
after another test.

1. For each of the three bugs, explain how unrestricted global access made it possible.
2. Design a replacement interface (header only): no object may be visible outside the
   module, invalid values must be impossible to store, a fault must never be hidden by a
   later warning, and tests must be able to start from a known state.
3. Implement it and test it. State where the state now lives in memory and what the RAM
   cost is compared with the original.
4. The timer interrupt writes the uptime and the main loop reads the status and message.
   Which accesses are safe on a single-core 32-bit microcontroller without extra
   protection and which are not? (You do not need to implement the protection.)

## 10. The packet handler ★★★ (debugging, design)

```c
void handle_packet(const uint8_t *payload, uint16_t length)
{
    uint8_t copy[length];              /* work on a private copy */

    memcpy(copy, payload, length);
    decrypt_in_place(copy, length);
    dispatch(copy, length);
}
```

`length` is taken from the packet header. The task runs on a 1,024-byte stack.

1. Name every distinct way this function can fail, including the case `length == 0`.
2. What does `-fstack-usage` report for this function, and what does that do to a
   worst-case stack calculation for the task?
3. The protocol's maximum payload is 256 bytes. Rewrite the function so that its stack
   use is a compile-time constant and oversized packets are rejected. Where would you put
   the 256-byte buffer, and what are the consequences of each choice (in the frame,
   `static` in the function, owned by the caller)?
4. Which compiler flags would have stopped the original from being merged?

## 11. Survive long enough to say why ★★★★ (implementation, systems)

On a hosted POSIX system (Linux or macOS), write a program that recurses without bound
and, instead of dying silently with a segmentation fault, prints
`stack overflow: fault while N calls deep` to standard error and exits with status 3.

Constraints and questions:

- You may use `sigaction` and `sigaltstack`. Explain why installing an ordinary handler
  with `sigaction` alone does not work for this particular fault.
- The handler may call only async-signal-safe functions. Which of `printf`, `write`,
  `exit`, `_exit`, `malloc` are allowed?
- Where must the memory for the alternate stack live, in terms of storage duration, and
  why?
- Why can the handler not simply return?
- Why is this program not a substitute for sizing the stack correctly?

## 12. A stack budget with nested interrupts ★★★★ (design, analysis)

A bare-metal Cortex-M4 firmware (no RTOS, no floating point, single stack) has:

| Function | Frame (bytes) | Calls |
|---|---|---|
| `main` | 24 | `control_step`, `comms_poll`, `log_flush` |
| `control_step` | 56 | `pid_update`, `adc_read` |
| `pid_update` | 40 | — |
| `adc_read` | 16 | — |
| `comms_poll` | 32 | `frame_decode` |
| `frame_decode` | 152 | `crc16` |
| `crc16` | 8 | — |
| `log_flush` | 96 | `uart_write` |
| `uart_write` | 24 | — |
| `uart_isr` (priority low) | 16 | `ring_push` |
| `ring_push` | 8 | — |
| `timer_isr` (priority high, can preempt `uart_isr`) | 32 | `control_tick` |
| `control_tick` | 48 | — |

Exception entry pushes 32 bytes plus up to 4 bytes of alignment padding. Startup code
contributes 8 bytes below `main`.

1. Compute the worst-case stack depth of the main program alone.
2. Compute the worst-case total with interrupts, stating your assumption about which
   handlers can be active at the same time.
3. Choose a stack size. State the margin you add and what it is meant to cover.
4. A colleague's watermark test, run for ten minutes on the bench, reports a high-water
   mark of 244 bytes and concludes that 320 bytes is enough. Find a combination of the
   frames above that gives exactly 244, and explain what the test did not exercise.
5. Describe a verification plan that would let you defend your number in a design
   review: which measurements, for how long, under what stimulus, and which hardware or
   linker-script protection you would add as a backstop.
