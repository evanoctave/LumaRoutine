---
id: lib-c-error
title: eos_error - error propagation, error trace and assertions
type: doc
domain: c
tags: [library, error-handling, assertions, firmware, goto-cleanup]
verified: "make test, make SAN=1 test and make CC=clang test passed on Linux x86-64 (gcc 13.3, clang 18.1) and Cortex-M4 compile-only with arm-none-eabi-gcc 13.2 on 2026-12-23; not run on hardware"
updated: 2026-12-23
---

# eos_error - error propagation, error trace and assertions

**What it is.** A small toolkit on `eos/status.h`: early-return and goto-cleanup macros, a
caller-owned ring of the last N error records, assertions with a replaceable handler, and argument
checks. No heap. The trace and formatter use no stdio; only the hosted default assertion handler
does.

**What it is not.** Not a logger (see `../log/`), not exceptions, not a crash-dump or reset system.

## Error-handling conventions of the eos libraries

**1. Fallible functions return a status.** `eos_status_t`: `EOS_OK` is 0, errors are negative,
results come back through pointer parameters. Public fallible functions are usually marked
`EOS_NODISCARD`, so ignoring the status is a compiler warning.

**2. No `errno` as the error channel.** `errno` is set on the side, is meaningful only right after a
call that signalled failure, and the next library call may overwrite it. A return value cannot get
separated from its call. Code that wraps POSIX reads `errno` immediately and converts it to a status.

**3. No exceptions.** C has none, and C++ firmware is often built with them disabled. Explicit
returns make every exit path visible in the source.

**4. Sort the failure before handling it.**

| What went wrong | Example | Response |
|---|---|---|
| The outside world | device does not answer, bad packet, pool empty | return a status; the caller decides |
| Bad argument to a public function | NULL pointer | `EOS_REQUIRE` -> `EOS_ERR_ARG`, never a crash |
| Caller broke an internal contract | internal function called out of order | `EOS_PRECONDITION` |
| This code is wrong | impossible switch case, broken invariant | `EOS_ASSERT`, `EOS_PANIC` |

Never assert on input you do not control: that turns a bad packet into a reboot.

**5. Record at the origin, add context on the way up.** The lowest layer knows the address or index;
higher layers know what they were trying to do.

**6. One resource, one label: goto-cleanup.** C has no destructors. Release in reverse order of
acquisition through labels that fall through into each other.

### Worked example: three resources, or none

From `examples/error_demo.c` (resources are simulated):

```c
static eos_status_t session_start(session_t *session, eos_error_trace_t *trace, size_t samples)
{
    eos_status_t st;
    uint8_t *buffer = NULL;

    EOS_REQUIRE_NOT_NULL(session); /* nothing held yet: a plain early return is fine */
    EOS_REQUIRE(samples > 0u);

    EOS_TRY_GOTO(st, EOS_ERROR_NOTE(trace, bus_claim(trace, 1u), STEP_BUS), fail);
    EOS_TRY_GOTO(st, EOS_ERROR_NOTE(trace, buffer_take(trace, &buffer, samples), STEP_BUFFER),
                 fail_release_bus);
    EOS_TRY_GOTO(st, EOS_ERROR_NOTE(trace, log_open(trace, 3u), STEP_LOG), fail_give_buffer);

    /* Commit: only now, when nothing can fail any more, is the caller's object modified. */
    session->samples = buffer;
    session->sample_capacity = samples;
    session->active = true;
    return EOS_OK;

fail_give_buffer:
    buffer_give();
fail_release_bus:
    bus_release();
fail:
    return st;
}
```

Read a label as "what I still hold when I jump here". The step that failed is never released: it
acquired nothing. Real output when the third step fails:

```text
failing step: log
    + bus 1 claimed
    + buffer of 32 bytes taken
    - buffer given back
    - bus released
    session_start -> EOS_ERR_IO (input/output error)
    trace: 2 record(s) kept of 2 noted
      [0] EOS_ERR_IO at error_demo.c:66 ctx=0x00000003
      [1] EOS_ERR_IO at error_demo.c:106 ctx=0x00000003
```

Record 0 is the origin, record 1 the caller that was affected.

Mistakes this pattern prevents, and ones it does not:

* `EOS_TRY` returns immediately. Using it while holding a resource is a leak; use `EOS_TRY_GOTO`.
* Jumping to the label one step too late releases something never acquired.
* The label order must be the reverse of the acquisition order; nothing checks this for you. Test
  every failure path, as the demo does.

## Quick start

```c
#include <stdio.h>
#include "eos/error.h"

static eos_status_t set_rate(eos_error_trace_t *trace, uint32_t hz)
{
    EOS_CHECK_CTX(trace, hz <= 1000u, EOS_ERR_RANGE, hz);
    return EOS_OK;
}

int main(void)
{
    eos_error_record_t slots[8], last;
    eos_error_trace_t trace;
    char text[EOS_ERROR_FORMAT_SIZE];

    EOS_TRY(eos_error_trace_init(&trace, slots, EOS_ARRAY_LEN(slots)));
    if (set_rate(&trace, 5000u) != EOS_OK && eos_error_trace_latest(&trace, &last) == EOS_OK
        && eos_error_format(&last, text, sizeof text) == EOS_OK) {
        puts(text);
    }
    return 0;
}
```

(`EOS_TRY` in `main` works only because a status is an `int`-compatible enum and `EOS_OK` is 0; a
negative status becomes some non-zero exit code.)

## API summary

| Symbol | Purpose | Complexity | ISR-safe? |
|---|---|---|---|
| `EOS_TRY`, `EOS_TRY_GOTO` | propagate a non-OK status | O(1) | yes |
| `EOS_CHECK`, `EOS_CHECK_GOTO` | fail with a status if a condition is false | O(1) | yes |
| `EOS_TRY_CTX`, `EOS_CHECK_CTX`, `EOS_ERROR_NOTE` | the same, and record it | O(1) | yes, one context per trace |
| `EOS_REQUIRE`, `_NOT_NULL`, `_OR_RETURN` | argument checks | O(1) | yes |
| `eos_error_trace_init`, `_clear` | set up, empty | O(1) | yes, one context per trace |
| `eos_error_trace_push`, `eos_error_note` | append a record | O(1) | yes, one context per trace |
| `eos_error_trace_count`, `_total`, `_get`, `_latest` | read back, oldest first | O(1) | yes, one context per trace |
| `eos_error_format`, `eos_error_basename` | record to one line of text | O(length) | yes |
| `EOS_ASSERT`, `EOS_PRECONDITION`, `EOS_PANIC` | call the assertion handler | O(1) | depends on the handler |

Three subtleties: `EOS_CHECK` evaluates `status` only when the condition fails; `EOS_ERROR_NOTE`
evaluates `context` even on success, in no defined order relative to `status`; `EOS_ASSERT` does not
evaluate its condition at all when assertions are disabled, so it must have no side effects.

## Assertions

`eos_error_assert_failed(file, line, expr)` is a weak symbol; define your own to replace it. It must
not return.

| Build | Default behaviour |
|---|---|
| hosted | prints `file:line: assertion failed: expr` to stderr, flushes, `abort()` |
| freestanding (`-ffreestanding`, or `EOS_ERROR_HOSTED=0`) | loops forever |

The freestanding default does not disable interrupts, feed or stop a watchdog, or reset: interrupts
keep running unless you replace it. A toolchain with newlib counts as hosted unless you pass one of
the flags above. An example replacement for a Cortex-M part using CMSIS (compiled, not run):

```c
#include "stm32f446xx.h"
#include "eos/error.h"

/* Placed in a section that your linker script and startup code must leave uninitialized,
 * otherwise the values are zeroed after the reset. */
__attribute__((section(".noinit"))) volatile struct { const char *file; uint32_t line; } g_crash;

void eos_error_assert_failed(const char *file, uint32_t line, const char *expr)
{
    (void)expr;
    __disable_irq();
    g_crash.file = file;
    g_crash.line = line;
    NVIC_SystemReset();
}
```

A garbage value is in `g_crash` after power-up, and `file` is meaningful only for the same firmware
image; a real design adds a validity marker.

Options: `EOS_ERROR_ASSERT_ENABLE` (1), `EOS_ERROR_ASSERT_TEXT` (1; 0 drops expression strings),
`EOS_ERROR_FILE` (`__FILE__`), `EOS_ERROR_HOSTED` (`__STDC_HOSTED__`).

## Design rationale

* **Macros only for control flow.** A function cannot `return` or `goto` for its caller. Everything
  else is a function.
* **Caller-owned trace, no global "last error".** No hidden state; each context can have its own.
  The cost is passing a pointer around; a NULL trace records nothing.
* **Overwrite oldest.** The newest errors are kept and `total - count` says how many were lost. The
  first error of a cascade can be the one lost, so size the ring for a whole cascade.
* **File as a pointer, not a copy.** Constant time and no string storage per record.
* **No `printf` in the formatter**, to avoid linking a printf implementation into firmware.
* **Assertion handler in its own translation unit**, weak, so replacing it needs no configuration.

## Memory and performance

RAM on Cortex-M4: `eos_error_trace_t` 20 bytes, each `eos_error_record_t` 16 bytes (x86-64: 40 and
24), measured from symbol sizes with `nm -S`. Each asserting or noting call site also stores its
file name (the compiler may merge identical strings) and, for assertions, the expression text.

| Object, `.text` from `size` | Cortex-M4 `-Os` | x86-64 `-Os` |
|---|---|---|
| `error.o` (trace and formatter) | 560 | 1146 |
| `error_assert.o` (default handler) | 2 (freestanding loop) | 204 (hosted) |

`error.o` also needs `eos_status_name` from `../common/` (`status.o`: 954 bytes on Cortex-M4,
including its strings).

```sh
# from reusable-libraries/c ; same command for error_assert.c
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
  -Ierror/include -Icommon/include -c error/src/error.c -o /tmp/e.o && arm-none-eabi-size /tmp/e.o
gcc -std=c11 -Os -Ierror/include -Icommon/include -c error/src/error.c -o /tmp/h.o && size /tmp/h.o
```

## Concurrency and interrupt safety

The trace has no locking. Give each context (main loop, each interrupt priority, each thread) its own
trace, or serialize access yourself, including readers. The macros, `basename` and `format` keep no
state. A replacement assertion handler must be safe in whatever context can assert.

## Limitations

* One 32-bit context value per record; no timestamp, no cause chain beyond record order.
* Records live in ordinary RAM and are lost on reset unless you place the storage somewhere retained.
* `__FILE__` may be a long path that ends up in the binary; see `EOS_ERROR_FILE`.
* `total` saturates at `UINT32_MAX`.
* The macros require the enclosing function to return `eos_status_t` (except
  `EOS_REQUIRE_OR_RETURN`).

## Verification

Run on Linux x86-64, 2026-12-23, all passed:

* `make test`, `make SAN=1 test`, `make CC=clang test` (from a clean tree): 4 test programs (default,
  assertions off, no expression text, default handler), including a fixed-seed randomized trace test
  against a model. No TSan run: the library has no threads.
* Cortex-M4 freestanding compile of both sources with `-Werror` (compile only).
* `examples/error_demo.c` run; `include/eos/error.h` syntax-checked as C++20.

Not run on hardware or an emulator. Not built on macOS or arm64.

## Related

Textbook: `tb-2-06-error-handling-strategies`, `tb-1-12-defensive-c-and-coding-standards`,
`tb-4-09-watchdogs-and-fault-handling`. Libraries: `../common/`, `../log/`, `../mempool/`.

## Licence

MIT - see the repository `LICENSE`.
