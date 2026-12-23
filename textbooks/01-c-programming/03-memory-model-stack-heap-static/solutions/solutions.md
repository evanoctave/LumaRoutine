---
id: tb-1-03-memory-model-stack-heap-static-solutions
title: "Solutions — The memory model: stack, heap and static storage"
type: doc
domain: c
tags: [solutions, memory-model, stack, static-storage]
updated: 2026-12-22
---

# Solutions — 1.03 The memory model: stack, heap and static storage

Read a solution only after you have written your own answer. Source files for the
implementation exercises are in this directory; `make test` builds and runs all of them
(verified with gcc 13.3 and clang 18.1 on Linux x86-64, also with `SAN=1`; `ex11` was
verified on Linux only). The lab's reference solution is in `lab/` with its own
`NOTES.md`.

---

## 1. Classify every object

| Item | Duration | Linkage | Where | Flash / RAM |
|---|---|---|---|---|
| A `sample_rate_hz` | static | external | `.data` | both: 4 bytes of initial value in flash, 4 bytes of RAM |
| B `adc_raw` | static | internal | `.bss` | RAM only, 512 bytes |
| C `fw_version` | static | external | `.rodata` | flash only, 3 bytes |
| D `mode_name` (pointer) | static | internal | `.data` | both, 4 bytes each: the pointer is not `const`, so it must be writable |
| E `"idle"` (characters) | static | none (a literal is not an identifier) | `.rodata` | flash only, 5 bytes |
| F `extern ... tick_ms` | — | external | nothing here | none: a declaration reserves no storage; the definition elsewhere does |
| G `average` | — | external | `.text` | flash |
| H `n` | automatic | none | register `r1` (stack only if spilled) | neither statically |
| I `calls` | static | none | `.bss` | RAM, 4 bytes |
| J `sum` | automatic | none | register or stack frame | neither statically |
| K `scratch` (pointer) | automatic | none | register or stack frame | neither statically |
| L the 16 bytes | allocated | none | heap | RAM, at run time, plus allocator overhead |
| M `bias` | automatic | none | register, stack, or folded into the code as a constant | neither as an object |

Points people miss:

- **D versus E.** One line declares two objects. Writing `static const char *const
  mode_name = "idle";` would make the pointer constant too and move D to `.rodata`,
  saving 4 bytes of RAM.
- **F** reserves nothing. `volatile` and `extern` say how to access an object that
  another file defines.
- **I** is a static local: same section rule as a global with no initialiser.
- **M** is `const` but automatic. `const` alone never puts an object in `.rodata`; static
  storage duration is required as well.

## 2. Predict the output

```text
30
35
40
```

`n` is static: it is initialised to 10 once, before `main`, and keeps its value between
calls (15, 20, 25 after the three calls). `m` is automatic: it is created and set to 10 on
every call, so it is always 15 when added. The sums are 15+15, 20+15, 25+15.

Follow-up. The order in which the arguments of one call are evaluated is unspecified, so
the three *values* are fixed but which value lands in which position is not. Verified:
after the three calls above, a further `printf("%d %d %d\n", counter(), counter(),
counter());` printed `55 50 45` with gcc 13.3 and `45 50 55` with clang 18.1 on the same
machine. Both are conforming. A function with a static local is a function with a side
effect; never call such a function more than once inside one expression.

## 3. What moves in the `size` report?

Baseline: text 2668, data 4, bss 1108.

| Change | text | data | bss | Flash programmed | Static RAM |
|---|---|---|---|---|---|
| (a) zero static buffer | 2668 | 4 | 3156 | +0 | +2048 |
| (b) initialised static | 2668 | 2052 | 1108 | +2048 | +2048 |
| (c) `const` initialised static | 4716 | 4 | 1108 | +2048 | +0 |
| (d) local array in `main` | 2668 + a few bytes of code | 4 | 1108 | a few bytes | +0 |
| (e) stack 1024 → 2048 | 2668 | 4 | 2132 | +0 | +1024 |

- (a) is `.bss`: a size in a header, zeroed by startup code. Nothing is stored.
- (b) is `.data`: 2,048 bytes of initial values in flash (2,047 of them zero, stored
  anyway) *and* 2,048 bytes of RAM. This is the expensive one.
- (c) is `.rodata`, which `size` counts under `text`. Flash only.
- (d) is automatic. It appears in no column except as a few instructions, but it needs
  2,048 bytes of a 1,024-byte stack at run time. `main`'s frame alone now extends past
  `_sstack`, through all of `.bss` and `.data`, and below the start of RAM. **This is the
  one that
  breaks the program while the report looks unchanged.** `-fstack-usage` and
  `-Wstack-usage=` would show it; `size` never will.
- (e) appears under `bss` only because this particular linker script reserves the stack
  as a no-contents output section. Many scripts compute the stack top from the end of RAM
  instead, and then the stack is in no `size` column at all.

The flash image grows in (b) and (c) (and negligibly in (d)).

## 4. The label that sometimes works

1. `label` has automatic storage duration, so its lifetime ends when the block it was
   declared in is left, here the function body. C11 6.2.4: the value of a pointer becomes
   indeterminate when the object it points to reaches the end of its lifetime, and using
   the object is undefined behaviour. The pointer is unusable from the instant
   `make_label` returns, before the caller executes a single instruction with it.
2. Returning from a function only moves the stack pointer back up. The 24 bytes still
   contain `sensor-3` until some later call's frame is laid over them. `puts` receives
   the stale address, and whether its own frames (and those of the functions it calls)
   reach those particular bytes before it has finished reading them depends on frame
   sizes, that is on the compiler, the optimisation level and the C library. In a debug
   build the layout often leaves the bytes alone; in a release build `make_label` may be
   inlined and the array's slot reused immediately.
3. Three designs:

   | Design | Owner of the bytes | Lifetime | Reject it when |
   |---|---|---|---|
   | Caller passes `char *out, size_t capacity` | caller | whatever the caller chooses | almost never; it is slightly more verbose at the call site |
   | Function returns a `static` buffer | the function (one buffer, shared) | whole program | two results must coexist, or the function can be called from an interrupt or a second thread |
   | Function returns `malloc`ed memory | caller, after the call | until `free` | firmware without a heap; hot paths; anywhere a forgotten `free` is costly |

4. `ex04_label.c` implements all three so that their behaviour can be compared. The
   firmware choice is `label_format()`:

   ```c
   static int label_format(char *out, size_t capacity, int id)
   {
       if (out == NULL || capacity == 0) {
           return -1;
       }
       return snprintf(out, capacity, "sensor-%d", id);
   }
   ```

   It returns what `snprintf` returns: the length the full text needs. The caller detects
   truncation with `result >= (int)capacity`. Real output:

   ```text
   A caller buffer : "sensor-1" "sensor-2" (truncated copy: "sen")
   B static buffer : "sensor-4" "sensor-4"  <- same buffer, first result lost
   C heap          : "sensor-5" "sensor-6"
   ex04: PASS
   ```

## 5. How deep can it go?

1. $\lfloor 8{,}388{,}608 / 1088 \rfloor = 7710$ frames. The real number is lower because
   (i) the stack region is not empty when `main` starts: the kernel puts the environment
   strings, the argument strings, the `argv`/`envp` arrays and an auxiliary vector at the
   top, and the C runtime's and `main`'s own frames follow; (ii) the kernel randomises the
   starting stack address within the region (part of ASLR), consuming a variable amount;
   and the 8 MiB limit covers all of it. $7710 - 7697 = 13$ frames is about 14 KiB.
2. $\lfloor (1024 - 48) / 32 \rfloor = \lfloor 30.5 \rfloor = 30$.
3. The interrupt can arrive at the deepest point, so its whole cost must be reserved:
   $32 + 4 + 72 = 108$ bytes. $\lfloor (1024 - 48 - 108) / 32 \rfloor = \lfloor 27.1
   \rfloor = 27$.
4. At depth 27 the worst case is $48 + 27 \times 32 + 108 = 1020$ bytes: 4 bytes of
   margin. Do not ship it. Every number in the sum came from one build with one compiler
   version; a different optimisation flag, a toolchain update or one added local variable
   changes a frame by more than 4 bytes, and nothing would report the overflow. Either
   enlarge the stack or bound the recursion well below the limit, and keep a watermark
   check in the firmware.

## 6. One buffer, two results

1. Exactly two outputs are possible: `192.0.2.1 -> 192.0.2.1` and
   `192.0.2.254 -> 192.0.2.254`. Both calls return the *same pointer*, so `printf` prints
   one buffer twice; its content is whatever the call that ran *last* wrote. The order of
   evaluation of function arguments is unspecified (C11 6.5.2.2). Verified with
   `ex06_ip_str.c`: gcc 13.3 printed `192.0.2.1 -> 192.0.2.1`, clang 18.1 printed
   `192.0.2.254 -> 192.0.2.254`.
2. No undefined behaviour and no dangling pointer: the buffer has static storage
   duration, so the pointer is valid for the whole run. The behaviour is *unspecified*
   (one of a set of allowed outcomes), and both outcomes are wrong for the programmer.
   That is what makes this bug hard: no tool flags it.
3. Main loop calls `ip_str(a)`; `snprintf` has written `10.0.` when the interrupt fires.
   The handler calls `ip_str(b)`, which rewrites the whole buffer and returns. The main
   loop's `snprintf` resumes and continues writing *its* remaining characters at its
   saved position, producing a mixture of two addresses, or the main loop finishes and
   then logs the handler's address as its own. The function is not reentrant because it
   has exactly one instance of its state.
4. Let the caller own the storage (`ip_format()` in `ex06_ip_str.c`):

   ```c
   static const char *ip_format(uint32_t ip, char *out, size_t capacity);
   ```

   Each call writes to a different buffer, so results coexist, and a handler that uses
   its own local buffer cannot disturb the main loop. This is exactly how the standard
   library evolved: `inet_ntoa` (static buffer) was superseded by `inet_ntop` (caller
   buffer).

## 7. A recursion that refuses

Full solution: `ex07_depth_guard.c`. The core is a guard that turns addresses into a
distance without ever comparing pointers:

```c
static int guard_ok(struct guard *g, uintptr_t here)
{
    size_t used = (size_t)(here > g->anchor ? here - g->anchor : g->anchor - here);

    if (used > g->worst_seen) {
        g->worst_seen = used;
    }
    return used <= g->budget;
}
```

Design decisions:

- **`uintptr_t`, not pointers.** `&marker` in one call and `&anchor` in another point to
  different objects; `<` or `-` on them is undefined behaviour. Converting each to
  `uintptr_t` is implementation-defined and gives the address on every flat-memory
  platform. Comparing the integers is ordinary arithmetic.
- **Absolute difference.** Taking the larger minus the smaller makes the code independent
  of the direction of stack growth.
- **`volatile char marker` in every level.** Its address stands for "where the stack is
  now". `volatile` stops the compiler from keeping it in a register, and using it after
  the recursive call stops the call from being turned into a jump.
- **Check before descending.** The guard runs at the top of each level, so the overshoot
  is at most one frame, as the specification allows. The budget must therefore be set
  below the real limit by at least one frame plus whatever the deepest level calls.

Real output (gcc 13.3, `-O0`):

```text
depth 100:       result 100, stack reached 6488 bytes
depth 1,000,000: result -2 (too deep), stack reached 65560 of 65536 bytes
ex07: PASS
```

Why the measured distance is not the true stack use: it is the distance between two
*locals*, so it excludes the part of the deepest frame that lies below `marker`
(saved registers, the frames of anything the deepest level calls) and everything above
the anchor. It is a lower bound with a roughly constant error, which is why a margin is
needed.

Where it stops working: under AddressSanitizer with use-after-return detection (the
default with current gcc and clang on Linux), address-taken locals are moved to a separate
"fake stack", so their addresses no longer track the real stack pointer; the first check
measured about 2 MiB and refused everything. `make test` therefore runs this program with
`ASAN_OPTIONS=detect_stack_use_after_return=0` when `SAN=1`. It also degrades if the
compiler inlines the recursion or keeps `marker` in a register, which is why the Makefile
builds it at `-O0`.

## 8. Read the image

1. Everything with contents and a load address in flash: `.text` (`0x56c`) + `.rodata`
   (`0x500`) + `.data` (`0x4`) = `0xa70` = 2,672 bytes, at `0x00000000`–`0x00000a6f`.
   (This equals `text + data` from `size`: 2668 + 4.)
2. Copy loop: reads `0x00000a6c`–`0x00000a6f` (the LMA of `.data`, `_sidata`), writes
   `0x20000000`–`0x20000003` (`_sdata` to `_edata`). One 4-byte word. Zero loop: clears
   `0x20000004`–`0x20000057` (`_sbss` to `_ebss`), `0x54` = 84 bytes.
3. The buffer grows by 4,032 = `0xfc0` bytes, and everything after it in RAM moves up by
   the same amount: `_ebss` = `0x20001018`, `_sstack` = `0x20001018` (already a multiple
   of 8), `_estack` = `0x20001418`. Flash usage does not change, because `.bss` stores
   nothing; one flash *word* changes value: word 0 of the vector table, the initial stack
   pointer. The `.data` load address stays `0x00000a6c` because nothing before it in
   flash changed size.
4. The stack region starts at `_sstack` = `0x20000058`, so the 48 bytes below it are
   `0x20000028`–`0x20000057`:
   - `0x20000048`–`0x20000057`: all 16 bytes of `g_control`;
   - `0x20000028`–`0x20000047`: `g_rx_buffer[32]` to `g_rx_buffer[63]` (the buffer starts
     at `0x20000008`).
5. A frame of `recurse` is 32 bytes: the compiler emits `push {r4, lr}` (8 bytes, at the
   top of the frame) then `sub sp, #24` for the `pad` array (the low 24 bytes), which the
   function fills with `0xA5`. The deepest frame occupies `0x20000028`–`0x20000047` and
   the one above it `0x20000048`–`0x20000067`. `g_control` therefore coincides with the
   low 16 bytes of the second-deepest frame, which are all `pad`. The saved `r4` and
   return address of the deepest frame landed in `g_rx_buffer[56..63]`. Which part of a
   frame hits which variable is pure arithmetic coincidence, which is why the symptoms of
   this bug look random.
6. Place the stack *first* in RAM, before `.data`, so that the lowest stack address is
   the start of RAM (`0x20000000`). Then the first push below the region addresses memory
   that does not exist, and the bus returns an error: a BusFault, which escalates to
   HardFault while the BusFault handler is disabled (the reset state). Tried for this
   solution by moving the `.stack` output section ahead of `.data` in a copy of
   `link.ld`: under QEMU the demo printed the `before:` line and then `*** HardFault ***`
   instead of silently continuing. Caveat for real hardware (not tested): when the fault
   is taken the stack pointer is still outside RAM, so a fault handler must load a
   known-good stack pointer before it does anything that uses the stack. The cost of this
   layout is nothing; the reason it is not universal is habit and the convention of
   letting heap and stack share the free space between them.

## 9. From globals to a module

1. - *Value 7 in `g_status`*: any of 40 files can assign any `int`. No code stands
     between a buggy writer and the variable, so no invariant ("only 0, 1, 2") can hold.
   - *Warning overwrote a fault*: the rule "a fault outranks a warning" lived in the heads
     of the people writing each assignment, not in one place. One writer who did not know
     the rule was enough.
   - *Order-dependent test*: static storage is initialised once, at program start. The
     second test in a process inherits whatever the first one left, and with raw globals
     there is no operation that means "back to power-on state".
2. `ex09_status.h` is one possible interface: `status_reset`, `status_tick`,
   `status_uptime_ms`, `status_report(level, message)`, `status_level`,
   `status_message(out, capacity)`. Properties to check in your own design:
   - no `extern` object declarations in the header at all;
   - the level is an `enum`, and the one function that stores it validates its argument
     and refuses anything else;
   - escalation is implemented once (`if (level > s_level)`);
   - the message is *copied out* into a caller buffer, not returned as a pointer into the
     module, so the caller's copy cannot change underneath it;
   - a reset function exists for tests (and for a genuine "clear faults" command).
3. `ex09_status.c` holds three file-scope `static` objects. They have static storage
   duration and no initialisers, so they are in `.bss`, exactly where the old globals
   were: 4 + 4 + 32 = 40 bytes of RAM before and after. The only cost is the code of the
   accessor functions and a call per access (commonly inlined with link-time
   optimisation). `ex09_main.c` tests it; output `ex09: PASS`.
4. Single core, 32-bit CPU, interrupt writes only the uptime:
   - The main loop reading a 32-bit `s_uptime_ms` is one load instruction, which an
     interrupt cannot split, so it never sees a half-updated value. The variable should
     still be `volatile` (or the read done in a short critical section), otherwise an
     optimiser that can see both functions may cache it.
   - `s_uptime_ms++` in the handler is a read-modify-write, safe only because nothing
     else *writes* the variable.
   - Level and message are written and read only by the main loop here, so they need no
     protection. The moment an interrupt handler calls `status_report`, the pair
     (level, 32-byte message) can be observed half-updated by the main loop, and the
     update and the copy-out both need interrupts masked around them. With the module
     interface that change is made inside two functions. With the globals it would be 40
     files. Details: [chapter 4.05](../../../04-embedded-systems/05-interrupts-and-exceptions/README.md).

## 10. The packet handler

1. Failure modes:
   - `length` is large (up to 65,535): the frame is far bigger than the 1,024-byte stack.
     The stack pointer moves into `.bss`/`.data` or below RAM; `memcpy` then overwrites
     up to 64 KiB of unrelated memory. No error is reported.
   - `length` is moderately large, say 900: the array itself fits, but the frames of
     `memcpy`, `decrypt_in_place`, `dispatch` and any interrupt do not. Same result, less
     obvious.
   - `length == 0`: a variable-length array must have a size greater than zero each time
     its declaration is reached; zero is undefined behaviour.
   - In every case an attacker or a corrupted header chooses the frame size; there is no
     path by which the function can refuse.
2. The `.su` line for `handle_packet` is marked `dynamic`, with a byte count that covers
   only the fixed part of the frame. A worst-case calculation for the task that reaches
   this function has no finite answer; a tool must report "unbounded" (the lab's
   `SB_ERR_UNBOUNDED`).
3. A rewrite with a compile-time frame:

   ```c
   #define PAYLOAD_MAX 256u

   int handle_packet(const uint8_t *payload, uint16_t length)
   {
       uint8_t copy[PAYLOAD_MAX];

       if (length == 0u || length > PAYLOAD_MAX) {
           return -1;                  /* reject: caller counts it and drops the packet */
       }
       memcpy(copy, payload, length);
       decrypt_in_place(copy, length);
       dispatch(copy, length);
       return 0;
   }
   ```

   Where the 256 bytes live:
   - *In the frame* (as above): reentrant and simple, but the task's worst-case stack
     grows by 256 bytes on every path through this function. On a 1,024-byte stack that
     is a quarter of the budget and must be confirmed with the stack analysis.
   - *`static` inside the function*: costs 256 bytes of `.bss` permanently and nothing on
     the stack, but the function is no longer reentrant: it must never be called from two
     contexts, and `dispatch` must not keep the pointer after returning.
   - *Owned by the caller* (passed in, typically the receive buffer itself, decrypted in
     place): no copy at all and the lifetime is explicit. Usually the best design; it
     requires that the caller does not need the encrypted bytes afterwards.
4. `-Wvla` (as an error) rejects the declaration outright. `-Wstack-usage=N` with any
   limit warns that the function's stack usage is unbounded. Both belong in the project's
   default flags.

## 11. Survive long enough to say why

Full solution: `ex11_altstack.c` (POSIX; verified on Linux x86-64 with gcc and clang; not
run on macOS). Real output:

```text
stack overflow: fault while 14950 calls deep; exiting with status 3
ex11: PASS (overflow reported, exit status 3)
```

- **Why `sigaction` alone fails.** By default the kernel runs a signal handler on the
  stack of the interrupted thread, by pushing a signal frame there. The signal in
  question *means* that the stack has no room. The kernel cannot build the frame, so it
  kills the process with the default action as if no handler existed. `sigaltstack`
  registers a separate memory block, and the `SA_ONSTACK` flag asks the kernel to switch
  to it for this handler.
- **Async-signal-safe functions.** `write` and `_exit` are allowed. `printf`, `exit` and
  `malloc` are not: the fault may have interrupted the program inside `printf` or
  `malloc` with their internal locks held or data structures half-updated, and `exit`
  runs `atexit` handlers and flushes stdio. The solution formats the number by hand into
  a small array on the alternate stack.
- **Storage duration of the alternate stack.** It must outlive every possible delivery of
  the signal, so static (as in the solution) or allocated and never freed. An automatic
  array in the function that installs the handler would be a dangling stack: the lifetime
  bug of section 9 of the chapter, one level up.
- **Why the handler cannot return.** Returning from a synchronous fault handler resumes
  at the faulting instruction, which faults again, forever. The only exits are `_exit`
  or a non-local jump to a context whose stack is intact.
- **Why this is not a fix.** The handler tells you *that* the stack was exhausted; the
  work in progress is lost and the process ends. It also only works because a hosted OS
  provides a guard region; a microcontroller has no equivalent unless you build one with
  an MPU or the placement trick of exercise 8. Diagnosis is not prevention: the stack
  still has to be sized and the recursion bounded.

Notes on the code: `g_depth` is `volatile sig_atomic_t`, the only object type the standard
guarantees can be read in a handler after being written by the interrupted code. Do not
run the program under AddressSanitizer, which installs its own `SIGSEGV` handler.

## 12. A stack budget with nested interrupts

1. Main program, heaviest path. The three branches below `main`:
   - `control_step` + max(`pid_update`, `adc_read`) = 56 + 40 = 96
   - `comms_poll` + `frame_decode` + `crc16` = 32 + 152 + 8 = **192**
   - `log_flush` + `uart_write` = 96 + 24 = 120

   $S_{\max}(\text{main}) = 8 + 24 + 192 = 224$ bytes.
2. Interrupts. Each activation costs the exception frame (32 + up to 4) plus its call
   chain:
   - `uart_isr`: 36 + 16 + 8 = 60
   - `timer_isr`: 36 + 32 + 48 = 116

   The timer has higher priority and can preempt the UART handler, so in the worst case
   both are active at once, on top of the deepest main path:
   $224 + 60 + 116 = 400$ bytes. (If the two had the *same* priority, only one could be
   active and the term would be $\max(60, 116)$, giving 340.) An interrupt cannot preempt
   itself, so each appears once.
3. 512 bytes is a reasonable choice: 400 plus 112 bytes (28 %) of margin. The margin
   covers what the table cannot: library routines and compiler helper functions without
   `.su` data, a later compiler or flag change that grows a frame, and code added without
   the table being recomputed. The margin is not a substitute for redoing the sum; the
   build should generate the `.su` files every time and a review should see the number.
4. 244 = 8 + 24 + 56 + 40 (startup, `main`, `control_step`, `pid_update` = 128) + 116
   (the timer interrupt). The test caught the timer firing during the *control* path. It
   never caught an interrupt during `frame_decode`, the deepest main path, and never
   caught the timer preempting the UART handler at that moment. Both require a
   coincidence of a few microseconds; ten minutes on a quiet bench is not evidence of
   absence. 320 bytes is 80 bytes less than a case that will eventually happen.
5. A defensible plan:
   - **Static**: generate `.su` files in the release configuration, compute the worst case
     per entry point (main, each handler) with a tool, and fail the build if the total
     exceeds the stack size minus the margin.
   - **Dynamic**: paint the stack at startup and report the high-water mark over the
     debug interface. Run a soak test of hours, not minutes, under stimulus designed to
     hit the worst case: maximum-length frames arriving continuously (so `frame_decode`
     is almost always active), the UART saturated, the timer at its highest rate, and
     error paths forced. The measured mark must never exceed the static number; if it
     does, the static model is missing an edge (often a function pointer).
   - **Backstop**: place the stack at the bottom of RAM or put an MPU no-access region
     below it, so that an overflow in the field is a fault that the fault handler can
     record (see [chapter 4.09](../../../04-embedded-systems/09-watchdogs-and-fault-handling/README.md)),
     not silent corruption; keep the watermark check in the shipped firmware and log it.
