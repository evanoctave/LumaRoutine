---
id: lib-c-fsm
title: eos_fsm - table-driven state machine engine
type: doc
domain: embedded
tags: [library, state-machine, run-to-completion, debounce]
verified: "make test, make SAN=1 test and make CC=clang test passed on Linux x86-64 (gcc 13.3, clang 18.1) on 2026-12-23; cross-compiled for Cortex-M4 with arm-none-eabi-gcc 13.2; not run on hardware"
updated: 2026-12-23
---

# eos_fsm - table-driven state machine engine

**What it is.** A flat finite state machine engine. You describe a machine as a `const` table of
transitions (plus optional entry and exit actions per state) and the engine runs it, one event at
a time, to completion. No dynamic allocation, no globals; the tables can live in flash.

**What it is not.** It is **not hierarchical**: no nested states, history or orthogonal regions.
It is not an event queue between an interrupt and the main loop, has no timers (your code turns
time into events, as the button example does), and is not thread-safe.

## Quick start

```c
#include "eos/fsm.h"

enum { OFF, ON, STATE_COUNT };
enum { TOGGLE, EVENT_COUNT };

static const eos_fsm_transition_t rows[] = {
    /* from, event,  next, guard, action */
    {OFF,    TOGGLE, ON,   NULL,  NULL},
    {ON,     TOGGLE, OFF,  NULL,  NULL},
};
static const eos_fsm_def_t def = {
    .transitions = rows, .num_transitions = 2,
    .num_states = STATE_COUNT, .num_events = EVENT_COUNT, .initial = OFF,
};

eos_fsm_t fsm;
eos_fsm_init(&fsm, &def, NULL);      /* validates the table; check the result */
eos_fsm_start(&fsm);                 /* entry action of the initial state */
eos_fsm_dispatch(&fsm, TOGGLE, 0);   /* fsm is now ON */
```

## Example: debounced button with long press

[`examples/button.c`](examples/button.c) is the machine, [`examples/button_demo.c`](examples/button_demo.c)
drives it with a scripted bouncing signal (`make && ./build/fsm_button_demo`), and
[`tests/test_button.c`](tests/test_button.c) checks it, including that every row fires.

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> DEBOUNCE_PRESS: DOWN
    DEBOUNCE_PRESS --> IDLE: UP (glitch)
    DEBOUNCE_PRESS --> PRESSED: TICK [stable]
    PRESSED --> DEBOUNCE_RELEASE: UP
    PRESSED --> HELD: TICK [long] / report LONG_PRESS
    DEBOUNCE_RELEASE --> PRESSED: DOWN (bounce)
    DEBOUNCE_RELEASE --> IDLE: TICK [stable] / report SHORT_PRESS
    HELD --> DEBOUNCE_HELD_RELEASE: UP
    DEBOUNCE_HELD_RELEASE --> HELD: DOWN (bounce)
    DEBOUNCE_HELD_RELEASE --> IDLE: TICK [stable] / report LONG_RELEASE
```

Two things to study:

* There are **two** release-debounce states. A flat machine has no memory of where it came from,
  so "go back to the previous state after a bounce" needs one state per origin.
* The long press is reported by a **transition action**, not by an entry action of `HELD`: a
  release bounce leaves `HELD` and re-enters it, which would report the press twice.

## API summary

"Cost" counts engine work; callbacks are extra. ISR-safe means callable from an interrupt
handler **provided all calls on that instance come from that one context**.

| Function | Purpose | Cost | ISR-safe |
|---|---|---|---|
| `eos_fsm_validate(def, &bad_row)` | check a description | O(rows) | yes (const data) |
| `eos_fsm_init(fsm, def, ctx)` | validate and reset an instance | O(rows) | yes, exclusive |
| `eos_fsm_set_trace(fsm, fn, ctx)` | observe every fired transition | O(1) | same context |
| `eos_fsm_start(fsm)` | run the initial entry action | O(1) + follow-ups | if the callbacks are |
| `eos_fsm_dispatch(fsm, ev, data)` | process one event to completion | O(rows) per event | if the callbacks are |
| `eos_fsm_post(fsm, ev, data)` | queue a follow-up, from a callback only | O(1) | inside a dispatch |
| `eos_fsm_state` / `eos_fsm_context` | read state / context | O(1) | yes |
| `eos_fsm_state_name` / `eos_fsm_event_name` | text for logs, never NULL | O(1) | yes |
| `eos_fsm_unhandled_count` / `eos_fsm_dropped_count` | diagnostics | O(1) | yes |

### Dispatch rules

1. Rows are scanned top to bottom. The first with a matching event, a matching `from` (or
   `EOS_FSM_ANY`) and a true guard wins. **Table order matters**: put specific rows before
   catch-all ones.
2. With `next == EOS_FSM_STAY` only the action runs. Otherwise, even if `next` is the current
   state: exit action, transition action, state change, entry action.
3. The trace callback runs last, so it prints after anything the actions printed.
4. No matching row: `on_unhandled` runs, `EOS_ERR_NOT_FOUND` is returned, the state is unchanged.
5. Posted events are processed in FIFO order before `dispatch` returns. A callback that calls
   `dispatch` on its own instance gets `EOS_ERR_BUSY`.

## Design rationale

* **Table, not nested `switch`.** The behaviour is data you can review row by row, validate and
  measure coverage on. A `switch` is faster to write for three states and can be fully inlined.
* **Linear scan, not a `state x event` matrix.** A matrix gives O(1) lookup but costs
  `states * events` entries, mostly empty, and cannot express several guarded rows per cell or
  `ANY`. For the tens of rows a flat machine should have, scanning is cheap.
* **Run-to-completion with a queue**, not recursive dispatch: an action never sees a half-finished
  transition and stack depth does not grow with chains of events.
* **Bounded follow-ups** (`EOS_FSM_MAX_FOLLOWUPS`, default 32): a cycle of posts returns
  `EOS_ERR_OVERFLOW` instead of hanging the main loop.
* **One data word per event** (`uintptr_t`): covers a byte, a timestamp or a pointer without the
  engine knowing anything about payloads.

When states start sharing many identical rows (and `ANY` is too blunt), you want a hierarchical
state machine or several small machines that exchange events.

## Memory and performance

Measured for Cortex-M4 (`-Os`, arm-none-eabi-gcc 13.2.1):

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
    -Iinclude -I../common/include -c src/fsm.c -o /tmp/fsm.o && arm-none-eabi-size /tmp/fsm.o
```

| Item | Bytes |
|---|---|
| `fsm.o` `.text` (`.data` and `.bss` are 0) | 846 |
| `eos_fsm_t` per instance, queue capacity 4 (RAM) | 64 |
| `eos_fsm_transition_t` per row (flash) | 12 |
| `eos_fsm_def_t` (flash) | 28 |
| example `button.o` `.text`, same command on `examples/button.c` | 525 |

Struct sizes were read with `arm-none-eabi-nm -S` from a file declaring arrays of those sizes.
The host object (gcc 13.3, x86-64, the default Debug build) has 3580 bytes of text, measured with
`size`; it is unoptimized and not comparable. The object references `memset` (the compiler emits
it to zero the instance), so a `-nostdlib` build must provide one. Execution time was not measured.

Stack use grows with whatever your callbacks use; the engine itself does not recurse.

## Concurrency and interrupt safety

No locks, no atomics, no interrupt masking. All calls on one instance must come from one context.
To feed a machine from an ISR and the main loop, have the ISR push events into a queue and
dispatch only from the main loop. The `busy` flag catches re-entry from callbacks; it is **not**
a protection against concurrent callers. Different instances may share one `const` definition and
run in different contexts.

## Limitations

* At most 254 states and 255 events.
* `validate` cannot check the lengths of `state_actions`, `state_names` and `event_names`; a short
  array is an out-of-bounds read. Size them with your `..._COUNT` enumerator.
* `validate` does not find unreachable states, dead rows (hidden by an earlier one) or missing
  transitions. Use the trace callback's row index to measure coverage in tests.
* `EOS_FSM_QUEUE_CAPACITY` changes the struct layout: set it for the whole build or not at all.
* The result of `dispatch` describes only the event you passed, not follow-ups.
* Callbacks must not call `eos_fsm_init` on their own instance.

## Verification

Run on Linux x86-64 with gcc 13.3 and clang 18.1 on 2026-12-23, all passing:
`make test`, `make SAN=1 test`, `make CC=clang test` (14 engine tests, 6 button tests). The engine
tests include a fixed-seed comparison of 300 random tables against a lookup-array model (guards
included, posting not). `src/fsm.c` and `examples/button.c` compile warning-free for Cortex-M4
with the command above. **Not run on hardware** and not run under an emulator.

## Related

`../common/` (status codes). Textbook: `tb-1-09-function-pointers-callbacks-state-machines`,
`tb-4-05-interrupts-and-exceptions`.

## Licence

MIT - see the repository `LICENSE`.
