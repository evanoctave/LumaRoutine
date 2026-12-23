---
id: dbg-006-kiln-resets-mid-firing-readme
title: "The kiln controller that resets mid-firing"
type: challenge
domain: debugging
tags: [memory-leak, heap, parser, rs485, c]
difficulty: 1
status: draft
verified: "broken tree: make test fails, make run runs out of heap in simulated hour 18; with solution/ applied make test passes (gcc 13.3 and clang 18.1, Linux x86-64). Host simulation only, no kiln hardware involved."
updated: 2026-12-23
---

# The kiln controller that resets mid-firing

## Scenario

You have inherited the firmware of a four-zone ceramics kiln controller. An HMI panel next to
the kiln sends setpoint commands to the controller over RS-485, five per second, as short ASCII
sentences:

```
$Z2,setpoint,1050.5,C*16
```

The controller decodes each sentence into a command object (`src/cmd.c`), queues it
(`src/link.c`), and the control loop takes the commands out of the queue and applies them.
The controller has a 48 KiB heap. When an allocation fails, its out-of-memory handler resets
the unit, the elements switch off, and a firing that should have taken 30 hours is scrap.

The hand-over note you were given:

> Three customers report a reset somewhere between hour 15 and hour 25 of a long glaze firing.
> Short bisque firings (8 h) are never affected. We cannot reproduce it on the bench: the
> same unit with the same panel ran 72 h in the lab without a hiccup. All three affected
> kilns are the big three-phase models where the element contactors sit in the same cabinet
> as the controller; the electrician on site measured ugly transients on the RS-485 pair
> whenever a contactor switches, and the panel's diagnostics page shows a steady trickle of
> commands that the controller did not accept. Lost commands are harmless by design — the
> panel repeats its setpoints continuously — so nobody looked further.
> The firmware was last changed for protocol v1.3 (the controller now verifies the sentence
> checksum instead of skipping it). Rolling back is not an option: v1.3 was the fix for a
> kiln that once acted on a corrupted setpoint.
> Raising the heap to 64 KiB moved the reset from hour ~18 to hour ~24. That is all we know.

The decoder and the link have been lifted out of the firmware and build on your machine,
together with a simulator that replays a firing: panel, noisy line, control loop.

## What you observe

```
$ make run
--- bench: quiet line ---------------------------------------------
build/firing_sim 30 0
firing: 30 h, 0 of 10000 lines damaged in transit, heap 49152 bytes
 hour     lines  rejected  pending   blocks    bytes
    3     54000         0        0        2      152
    6    108000         0        0        2      152
    9    162000         0        0        2      152
   12    216000         0        0        2      152
   15    270000         0        0        2      152
   18    324000         0        0        2      152
   21    378000         0        0        2      152
   24    432000         0        0        2      152
   27    486000         0        0        2      152
   30    540000         0        0        2      152
firing completed
--- plant: elements switching, about 1 line in 200 damaged --------
build/firing_sim 30 50 || echo "(firing_sim exit status $?)"
firing: 30 h, 50 of 10000 lines damaged in transit, heap 49152 bytes
 hour     lines  rejected  pending   blocks    bytes
    3     54000       257        0      730     8524
    6    108000       502        0     1402    16252
    9    162000       778        0     2182    25222
   12    216000      1051        0     2918    33686
   15    270000      1314        0     3662    42242
   18    313804      1525        0     4262    49142
OUT OF HEAP in hour 18 after 313804 lines: the controller resets here and the firing is lost
(firing_sim exit status 1)
```

`blocks` and `bytes` are the number and total size of heap blocks alive at that moment;
`pending` is the number of commands waiting in the queue.

```
$ make test
build/test_link
ok   test_decodes_a_valid_command
ok   test_rejects_bad_sentences
ok   test_queue_order_and_overrun
    heap: 508 block(s) / 5840 byte(s) still allocated after 1000 lines and link_destroy() (baseline 8)
    FAIL tests/test_link.c:190: after: expected 8, got 508
FAIL test_heap_returns_to_baseline
    heap: 80 of 400 lines left memory allocated behind them
    FAIL tests/test_link.c:237: leaking_lines: expected 0, got 80
FAIL test_decoder_owns_nothing_afterwards
1459 check(s), 2 failure(s)
make: *** [Makefile:44: test] Error 1
```

The functional tests pass: every sentence is accepted or rejected exactly as the protocol
document says.

## Your task

1. Find out **which memory** is not given back, and **under which circumstances**. Collect
   evidence before you change anything — you should be able to say what the 4262 blocks in
   hour 18 are.
2. Fix the defect so that `make test` passes and `make run` completes the 30-hour firing on
   the noisy line.
3. Write down, in two or three sentences, why the bench test could never have found this.

## Rules

- You may edit `src/cmd.c` and `src/link.c`.
- Do not edit `tests/`, `kit/`, `tools/`, `include/` or the `Makefile`. The wire format and the
  status codes are fixed by the protocol document: a sentence must still be accepted or
  rejected exactly as before.
- No help from an AI. `hints.md` exists; open one hint at a time, and only after you have
  spent at least ten minutes stuck.
- `solution/` is for afterwards.

## How to run

```
make            # build into build/
make run        # replay a firing on a quiet line, then on a noisy one
make test       # exit status 0 only when the defect is fixed
make SAN=1 test # the same tests under AddressSanitizer/UBSan (Linux; investigation aid)
make clean
build/firing_sim <hours> <damaged lines per 10000>
```

Everything runs on the host (Linux or macOS, gcc or clang). Nothing here needs hardware.

All allocations go through `kit/memtrack.h`, a thin wrapper around `malloc`/`free` that counts
live blocks. Read that header: it can list the blocks that are still alive
(`mt_dump_live`) and stop a debugger at one chosen allocation (`mt_break_on_serial`,
`MT_BREAK_SERIAL`).

## What you will practise

- Turning "it resets after many hours" into a number you can watch in seconds.
- Reading a heap from the outside: what is still allocated, how big, what is in it.
- Asking a leak checker or a debugger *who allocated this block*, and then asking the more
  useful question yourself: *who was supposed to free it?*
- Reasoning about ownership on every way out of a function.
