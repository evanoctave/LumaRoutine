---
id: tb-1-01-c-foundations-and-build-process-lab
title: "Lab — a tick-time library and tool, built from your own Makefile"
type: lab
domain: c
tags: [c, make, headers, stdint, scanf, printf, lab]
difficulty: 2
status: draft
prerequisites: [tb-1-01-c-foundations-and-build-process]
next: []
verified: "on Linux x86-64: make test fails on the skeleton in lab/ and passes with solutions/lab/ using gcc 13.3 and clang 18.1; solution also passes with SAN=1; not run on macOS; not hardware-tested"
updated: 2026-12-23
---

# Lab 1.01 — a tick-time library and tool

Time: 2 to 3 hours. Host only; no board needed.

Every firmware project has code like this: a periodic timer increments a counter (a *tick*),
and the rest of the program converts between ticks and human time. You write that small
module, a command-line front end, and the Makefile that builds them. The arithmetic is where
32-bit firmware commonly goes wrong, and the Makefile is where incremental builds commonly go
wrong.

## Setup

Work in `lab/`. Do not open `solutions/lab/` until your own version passes.

| File | State | You |
|---|---|---|
| `include/ticktime.h` | declarations and documentation complete; not yet a well-behaved header | repair it |
| `src/ticktime.c` | stubs that compile and return wrong values | implement |
| `src/main.c` | empty `main` | implement |
| `Makefile` | only the `test` rule | write the build rules |
| `tests/` | the self-check | read, never edit |

The unit tests use `reusable-libraries/c/test-framework/utest.h`, which the self-check finds by
searching upward from `lab/`. If you copy the lab outside the repository, set
`UTEST_DIR=/path/to/test-framework`.

Run `make test` first. Every check should fail. Read the whole output: it is the list of work.
Plain `make` reports `No rule to make target 'all'`, which is also expected until Task 4.

## Tasks

The order matters only for Task 4, which you can do first if you prefer to have a build.

### Task 1 — Observe before writing (10 minutes)

In `lab/`, run:

```console
$ cc -std=c11 -Iinclude -E tests/test_header.c
$ cc -std=c11 -Iinclude -fsyntax-only tests/test_header.c
```

Write down, in your own words, why the first command succeeds and the second fails, and which
stage of the pipeline is complaining.

### Task 2 — The header

Requirements:

- A source file whose first line is `#include "ticktime.h"` compiles.
- Including it twice in one translation unit compiles.
- No declaration, name or type in it changes.
- It includes what it uses and nothing more.

### Task 3 — The library

Implement the four functions in `src/ticktime.c`. The documentation comment above each
declaration is the specification. In addition:

- integer arithmetic only, no `float` or `double`;
- no dynamic memory, no global variables;
- helper functions, if you add any, are not visible to other translation units;
- no intermediate result may overflow for **any** argument values. For each multiplication and
  addition, write a one-line comment giving the largest value it can reach.

Think hardest about two cases: a conversion whose true result exceeds 32 bits, and a timeout
that starts shortly before the tick counter wraps.

### Task 4 — The Makefile

Requirements:

- `make` (goal `all`) builds `build/ttool` from `src/main.c` and `src/ticktime.c`.
- Each source is compiled separately into an object file under `build/`, then linked.
- Compile flags include `-std=c11 -Wall -Wextra -Wpedantic -Werror`.
- Compiling and linking use `$(CC)`.
- `make SAN=1` adds `-fsanitize=address,undefined` to both compiling and linking.
- A second `make` does nothing.
- Editing `include/ticktime.h` recompiles both sources. Editing only `src/main.c` recompiles
  only `main.c` and relinks.
- `make clean` removes the program and all objects, even if a file named `clean` exists.

Do not put compile commands in the `test` rule.

### Task 5 — The tool

`build/ttool` reads pairs of unsigned decimal integers, `ticks tick_hz`, from standard input
until end of file. `ticks` can be any 64-bit value, `tick_hz` any 32-bit value. Numbers are
separated by any white space. For each pair it prints one line to standard output:

```text
<ticks> ticks at <tick_hz> Hz = <days>d <HH>:<MM>:<SS>.<mmm>
```

Hours, minutes and seconds have two digits, milliseconds three, all zero-padded.

| Input condition | Behaviour |
|---|---|
| end of input between pairs (including empty input) | exit status 0 |
| something that is not a number | message on standard error, exit status 1 |
| input ends after the first number of a pair | message on standard error, exit status 1 |
| `tick_hz` is 0 | message on standard error, exit status 1 |

Lines already printed for earlier pairs stay printed. Negative numbers and numbers too large
for their type are outside this specification (see the extensions).

Use the `<inttypes.h>` macros for both reading and printing.

## Acceptance criteria and self-check

```console
$ make test
$ make test CC=clang
$ make clean && make SAN=1 test
```

All three end with `RESULT: all 18 checks passed`. Groups in the output:

| Group | Checks |
|---|---|
| A | the header is self-contained and guarded |
| B | the library passes `tests/test_ticktime.c` under the strict flags |
| C | the Makefile's commands and rebuild decisions, queried with `make -n`, `-q` and `-W` |
| D | the program's output and exit statuses |

The check cannot see two requirements, so verify them yourself: your overflow comments in
Task 3, and the absence of floating point (`grep -nE 'float|double' src/*.c`).

Finally, answer these in a notes file of your own:

1. Run `nm build/ticktime.o`. Which symbols are upper-case `T`, and why is that list exactly
   the header's?
2. Run `nm build/main.o`. Which symbols are `U`, and which file or library supplies each?
3. Run `make -n -W include/ticktime.h`. Explain each line.

## Troubleshooting

| What you see | Likely reason |
|---|---|
| `*** missing separator` | a recipe line starts with spaces; it must start with a tab |
| `undefined reference to 'tt_split'` | `ticktime.o` is not on the link command |
| `undefined reference to '__asan_...'` or `'__ubsan_...'` | sanitizer flag given when compiling but not when linking, or objects left over from a build with different flags |
| C1 fails although the build works | one command compiles and links together, or a flag is missing |
| C5 fails | a rule's target name differs from the file its recipe creates, so it always looks out of date |
| C6 fails | the header is not a prerequisite of the object files |
| B2 fails on a rounding or limit case | compute by hand the intermediate value for that test's arguments and compare it with the width of the type that holds it |
| D2 fails only for large values | a conversion or variable is narrower than the value; compare each format macro with its variable's declared type |
| D5 or D6 loops or exits 0 | the return value of `scanf` is not fully examined |

## Extensions

1. **Generated dependencies.** Replace the hand-written header prerequisite with `-MMD -MP`
   and `-include`. Add a second header included by only one source and show with `make -n -W`
   that only that object rebuilds.
2. **Strict input.** `scanf` accepts `-1` for an unsigned conversion and cannot report a
   too-large number safely. Rewrite the input with `fgets` and `strtoull`, rejecting both, and
   write tests for them.
3. **Cost on the target.** Run
   `arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -Iinclude -c src/ticktime.c`, then
   `nm` and `size` on the object. Find the undefined symbols you did not write, explain why the
   compiler needs them, and decide which functions you would keep out of an interrupt handler.
4. **Tighter warnings.** Add `-Wshadow -Wconversion -Wstrict-prototypes` and fix what appears
   without silencing anything by a cast you cannot justify.
