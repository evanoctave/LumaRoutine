---
id: lib-c-log
title: eos_log - leveled logging for firmware and host tools
type: doc
domain: embedded
tags: [library, logging, interrupts, vsnprintf, ring-buffer]
verified: "make test, SAN=1, TSAN=1 and CC=clang test passed on Linux x86-64 (gcc 13.3, clang 18.1) on 2026-12-23; log.c cross-compiled for Cortex-M4; not run on hardware or macOS"
updated: 2026-12-23
---

# eos_log - leveled logging with bounded work and no heap

## What it is / is not

A small logger in C11: six levels (TRACE, DEBUG, INFO, WARN, ERROR, FATAL), a compile-time
floor, run-time thresholds (global and per module tag), several sinks, printf-style formatting
into a fixed-size record, a hexdump helper, and a **deferred mode** that moves the slow output out
of the logging context.

It is **not** a transport (you write the sink that drives a UART, a file or a RAM trace), not a
binary or tokenised logger (text is formatted on the device), not persistent across reset, and not
a way to report errors to a caller (return an `eos_status_t` for that).

## Quick start

```c
#include <stdio.h>
#include "eos/log.h"

static void to_stdout(const eos_log_record_t *rec, void *ctx)
{
    char line[EOS_LOG_MSG_MAX + 64];
    (void)ctx;
    (void)eos_log_format_line(rec, line, sizeof line);
    puts(line);
}

int main(void)
{
    eos_log_add_sink(eos_log_default(), to_stdout, NULL, EOS_LOG_LEVEL_DEBUG);
    EOS_LOG_WARN("net", "retry %u of %u", 2u, 3u);
    return 0;
}
```

Output: `[         0] WARN  net: retry 2 of 3 (main.c:15)`. `examples/log_demo.c` adds a
timestamp source, ANSI colour when stderr is a terminal, a hexdump and deferred mode.

### Build-time options

| Macro | Default | Effect |
|---|---|---|
| `EOS_LOG_COMPILE_LEVEL` | `EOS_LOG_LEVEL_TRACE` | calls below it compile to nothing; may differ per source file |
| `EOS_LOG_WITH_LOCATION` | 1 | 0 keeps `__FILE__` strings and line numbers out of the binary; may differ per file |
| `EOS_LOG_MSG_MAX` | 128 | message bytes per record, 48 to 65535 |
| `EOS_LOG_MAX_SINKS` | 4 | sinks per logger |
| `EOS_LOG_MAX_MODULES` | 8 | per-tag overrides per logger |

The last three change struct layouts: set them for the **whole build**
(`target_compile_definitions(eos_log PUBLIC ...)`), never in one source file.

## API summary

`S` = number of sinks, `M` = number of module overrides.

| Symbol | Purpose | Complexity | ISR-safe? |
|---|---|---|---|
| `EOS_LOG_<LEVEL>(tag, fmt, ...)` | log to the default logger | as `eos_log_write` | deferred mode only, see below |
| `EOS_LOG_<LEVEL>_TO(log, tag, fmt, ...)` | log to your own logger | same | same |
| `eos_log_write`, `eos_log_vwrite` | the functions behind the macros | O(M + S + text) + sinks | deferred mode only, with conditions |
| `eos_log_puts` | log a ready string, no `vsnprintf` | O(M + S + `MSG_MAX`) + sinks | deferred mode |
| `eos_log_hexdump` | hex + ASCII, one record per 16 bytes | O(len) + sinks | deferred mode, but unbounded if `len` is |
| `eos_log_init` | reset a logger | O(struct) | no |
| `eos_log_default` | the one global logger | O(1) | yes |
| `eos_log_set_clock`, `set_lock` | install callbacks | O(1) | no: start-up only |
| `eos_log_set_level`, `get_level` | global threshold | O(1) | yes with an ISR-safe lock |
| `eos_log_set_module_level`, `clear_module_level`, `module_level`, `enabled` | per-tag thresholds, queries | O(M + S) | yes with an ISR-safe lock |
| `eos_log_add_sink`, `remove_sink`, `set_sink_level` | manage outputs | O(S) | do at start-up |
| `eos_log_set_deferred` | install or remove the ring | O(1) | no |
| `eos_log_flush` | deliver queued records | O(records) + sinks | **no** |
| `eos_log_pending`, `dropped` | ring statistics | O(1) | yes with an ISR-safe lock |
| `eos_log_level_name`, `format_line` | helpers for sinks | O(1), O(line) | yes |

## Design rationale

* **Three filters, cheapest first.** Compile-time removal costs nothing at run time and removes
  the format strings from flash. Run-time thresholds let you turn one module up without
  rebuilding. Per-sink levels let a slow UART show less than a RAM trace.
* **Removed calls are still type-checked.** A compiled-out macro becomes
  `sizeof(undefined_function(...))`. The operand of `sizeof` is never evaluated, so there is no
  code, no string and no side effect, but the compiler still checks the format against the
  arguments. The alternative, `((void)0)`, lets format bugs hide until someone lowers the level.
  Consequence: **never put a side effect in a log argument.**
* **Levels are macros, not an enum,** because `#if` cannot see enum constants.
* **Format in the caller, output later.** Deferred mode stores finished text, not the format
  pointer and arguments. Storing arguments would be faster in an interrupt, but `%s` arguments
  could point at memory that has changed by flush time, and `va_list` cannot be saved portably.
* **Full ring drops the newest record** and counts it. Overwriting the oldest would hand a writer
  a slot the flusher may be reading, and would destroy the records that show how a failure began.
  The loss is reported at the next flush.
* **Reserve, format, commit.** The lock covers only the reservation and the commit, so formatting
  never runs with interrupts disabled. The price: a flush stops at a record whose writer was
  preempted before committing, so that order is preserved.
* **One documented global:** the default logger returned by `eos_log_default()`. Without it every
  function in a call tree would need a logger parameter. It is zero-initialised, which is a valid,
  silent logger. Use `eos_log_init` and the `_TO` macros if you want none of it.

## Memory and performance

### RAM (Cortex-M4, default options, measured with `arm-none-eabi-gcc -S` on a `sizeof` probe)

| Object | Bytes |
|---|---|
| `eos_log_t` | 172 (the default instance is the only `.bss` in `log.o`) |
| `eos_log_record_t` (one ring slot) | 148 |

Stack, from `-fstack-usage` at `-Os`: a logging call uses about 265 bytes across
`write`/`vwrite`/`submit` (the frame of `submit` includes one record even in deferred mode),
**plus whatever `vsnprintf` and, in immediate mode, your sinks need** (neither measured here).
`eos_log_flush` uses 240 bytes plus the sinks. Size interrupt stacks with that in mind.

### Code size

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
    -Iinclude -I../common/include -c src/log.c -o log.o && arm-none-eabi-size log.o
```

Result with arm-none-eabi-gcc 13.2.1: `text 2750, data 0, bss 172`. Undefined symbols:
`vsnprintf`, `memcpy`, `memset`, `strcmp`, `strlen`, `__assert_func` (build with `-DNDEBUG` to
remove the last one; not measured). Host object (`size build/libeos_log.a`, x86-64 gcc 13.3,
Debug `-O0`): `text 9618`.

A call site below the compile level costs nothing: a function containing one
`EOS_LOG_DEBUG` measured 88 bytes of text at level 0 and 2 bytes (the `return`) at
`-DEOS_LOG_COMPILE_LEVEL=2`, and `strings` found neither the tag nor the format in the object.

### What `vsnprintf` costs on a microcontroller

It is usually much bigger than the logger. Measured by linking tiny programs for Cortex-M4 with
`-Os -ffunction-sections -fdata-sections -Wl,--gc-sections --specs=nosys.specs` (the images are
for size only and were never run):

| Program | newlib-nano (`--specs=nano.specs`) text | full newlib text |
|---|---|---|
| empty `main` | 1012 | 932 |
| `main` + one `vsnprintf` call (no logger) | 4853 | 27588 |
| logger, `eos_log_puts` only (no `vsnprintf` linked) | 2440 | 2356 |
| logger, one `EOS_LOG_INFO` with `%d` | 6357 | 29109 |

So formatting adds about 3.8 KB with newlib-nano and 27 KB with full newlib. newlib-nano omits
floating-point conversions unless you link with `-u _printf_float`. Its run time grows with the
format and arguments and was not measured here; measure it on your target with a cycle counter.

### The cost of logging in firmware

* **Time.** Formatting is the small part if the sink is slow. At 115200 baud with 8N1 framing a
  byte takes about 87 us, so a 60-character line occupies the wire for about 5 ms. A polling UART
  sink in immediate mode adds those 5 ms to the code that logged, which can change the very timing
  bug you are looking for. Use deferred mode, or a sink that only copies into a DMA buffer.
* **Flash.** Every format string and, with locations on, every file name is stored.
* **Disturbance.** Logging that changes behaviour is worse than none. Keep TRACE and DEBUG
  compiled out of timing-critical files.

## Concurrency and interrupt safety

The library never locks by itself. Give it `lock`/`unlock` callbacks that suit who logs:

| Who logs | Lock callbacks | Mode |
|---|---|---|
| one context | none | either |
| several threads | a plain mutex (never taken twice) | either |
| main loop and interrupts | save and disable interrupt mask; restore | **deferred only** |

**From an interrupt handler it is safe** to call `eos_log_puts`, `eos_log_write` and the macros
when all of these hold:

1. deferred mode is on (immediate mode would run your sinks inside the handler);
2. the lock callbacks mask interrupts, if more than one context logs. A mutex here deadlocks;
3. the clock callback is interrupt-safe;
4. for the formatting calls, your C library's `vsnprintf` neither allocates nor locks for the
   conversions used. Integers, characters and strings are the usual safe set and floating point
   the usual unsafe one with newlib, but this was not audited here **(unverified)**. Check your
   toolchain, or use `eos_log_puts`.

Masked sections are short: module lookup (string comparisons, at most `MAX_MODULES`), a level
check over the sinks, and index updates. Formatting and sinks run unmasked.

**Never from an interrupt:** `eos_log_flush`, `set_deferred`, `set_clock`, `set_lock`, `init`, and
sink registration. `flush` must have exactly one caller context.

A sink must not log to its own logger in immediate mode (a mutex would deadlock; without one it
recurses). In deferred mode it may: the record is queued for a later flush.

## Limitations

* `tag` and `file` are stored as pointers. In deferred mode they must still be valid at flush
  time: use string literals.
* Messages longer than `EOS_LOG_MSG_MAX - 1` are cut and end in `...`. The cut can split a
  multi-byte UTF-8 character.
* Timestamps are 32-bit and whatever unit your clock uses; they wrap.
* In immediate mode with several threads the sinks run under the lock, so a slow sink stalls every
  logging thread. Hexdump lines from one thread may be interleaved with other records.
* The drop counter saturates at `UINT32_MAX`; no further drop notices appear after that.
* Removing a sink during a flush may still deliver one more record to it.

## Verification

Run in this directory on Linux x86-64 (2026-12-23), gcc 13.3.0 and clang 18.1.3:

| Command | Result |
|---|---|
| `make test` | passed: `test_log` (19 tests), `test_log_threads` (2 tests) |
| `make SAN=1 test` | passed (ASan + UBSan) |
| `make CC=clang test` | passed |
| `make TSAN=1 test` | passed |
| the `arm-none-eabi-gcc` command above | compiled with no warnings |

The tests include a fixed-seed randomized comparison of deferred mode with a model queue, and
simulate an interrupt by logging from inside the clock callback. That is a simulation: **nothing
here has run on a microcontroller**, no interrupt behaviour has been observed on real hardware,
and nothing was built on macOS.

## Related

* `../common/` (status codes, `EOS_PRINTF_LIKE`), `../timing/` (a tick source for timestamps).
* `../ringbuf/` for a byte ring to feed a UART or DMA sink.

## Licence

MIT - see the repository `LICENSE`.
