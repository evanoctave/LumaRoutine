---
id: lib-c-cmdparse
title: eos_cmdparse - command interpreter core for serial consoles
type: doc
domain: embedded
tags: [library, console, parsing, uart, cli]
verified: "make test, make SAN=1 test and make CC=clang test passed on Linux x86-64 (gcc 13.3, clang 18.1) on 2026-12-23; cross-compiled for Cortex-M4 with arm-none-eabi-gcc 13.2; not run on hardware"
updated: 2026-12-23
---

# eos_cmdparse - command interpreter core for serial consoles

**What it is.** The portable core of a debug console: a line editor fed one received byte at a
time, an in-place tokenizer with double quotes and backslash escapes, a `const` command table with
argument-count checks and built-in `help`, and strict parsers for command arguments. Output goes
through your write callback. No dynamic allocation, no `stdio`, no globals.

**What it is not.** Not a UART driver, not a shell (no variables, pipes or scripting), and not a
terminal line editor with history, cursor movement or completion.

## Quick start

```c
#include "eos/cmdparse.h"

static eos_status_t cmd_led(eos_cmdparse_t *cli, size_t argc, char *const argv[])
{
    bool on;
    eos_status_t st = eos_cmdparse_parse_bool(argv[1], &on);
    if (st == EOS_OK) { board_led_set(on); }          /* your function */
    return st;
}
static const eos_cmdparse_cmd_t cmds[] = { {"led", "<on|off>", cmd_led, 1, 1} };

static eos_cmdparse_t cli;
static char line[64];
eos_cmdparse_init(&cli, cmds, 1, line, sizeof line, uart_write, NULL); /* check the result */
eos_cmdparse_set_echo(&cli, true);                    /* raw serial terminal */
eos_cmdparse_set_prompt(&cli, "> ");
for (;;) { eos_cmdparse_feed(&cli, uart_read_byte()); }
```

A runnable host version with three commands is [`examples/console_demo.c`](examples/console_demo.c):

```sh
make && printf 'help\nadd 1 0x10 0b11\nsum8 0102ff\n' | ./build/cmdparse_console_demo
```

## API summary

n = line length, c = number of commands.

| Function | Purpose | Cost | ISR-safe |
|---|---|---|---|
| `eos_cmdparse_init` | validate the table, set up an instance | O(c^2) | yes, exclusive |
| `eos_cmdparse_set_echo` | echo typed characters | O(1) | yes, same context |
| `eos_cmdparse_set_prompt` | set and print the prompt | writes | if `write` is |
| `eos_cmdparse_feed` | accept one byte, run a finished line | O(1); a terminator runs the command | **no** |
| `eos_cmdparse_execute` | run a whole line | O(n + c) + handler | **no** |
| `eos_cmdparse_tokenize` | split a line in place | O(n) | yes |
| `eos_cmdparse_puts` / `put_u32` / `put_i32` | output from handlers | O(length) | if `write` is |
| `eos_cmdparse_context` | your pointer | O(1) | yes |
| `eos_cmdparse_parse_u32` / `parse_i32` | integer with base prefix and range check | O(n) | yes |
| `eos_cmdparse_parse_hex` | hex digit pairs to bytes | O(n) | yes |
| `eos_cmdparse_parse_bool` | `on`/`off`/`true`/`false` | O(1) | yes |

"No" for ISR use is because handlers and a blocking UART write can take arbitrarily long. In the
receive interrupt, push the byte into a queue and call `feed` from the main loop.

### Syntax and editing rules

| Input | Effect |
|---|---|
| space, tab | separate words |
| `"a b"` | one word containing a space; `""` is an empty word; `x"y z"` is `xy z` |
| `\x` | literal `x`; `\n`, `\r`, `\t` are newline, carriage return, tab |
| CR, LF, CRLF | end of line |
| Backspace (0x08), DEL (0x7F) | erase one byte |
| Ctrl-C (0x03) | abandon the line |
| other control bytes | ignored |

Errors returned by `execute` (each also writes a message): `EOS_ERR_NOT_FOUND` unknown command,
`EOS_ERR_RANGE` wrong argument count, `EOS_ERR_FORMAT` bad quoting, `EOS_ERR_OVERFLOW` too many
words or a line too long, otherwise the handler's own status.

## Design rationale

* **In-place tokenizing.** Removing quotes and backslashes only shortens a word, so the output
  can be written over the input. The cost: the original line is destroyed.
* **Table in flash, linear search.** A console has tens of commands and a human on the other end;
  sorting or hashing would buy nothing.
* **Argument counts checked centrally**, so handlers may index `argv` without checking.
* **An overlong line is discarded, never truncated.** A truncated `erase 0x1000` could become a
  different, valid command.
* **Own number parser instead of `strtoul`.** `strtoul` accepts leading spaces and `-1` (which
  wraps), treats a leading `0` as octal and reports range errors through `errno`.
* **Echo is off by default**: host terminals and pipes already echo; raw UART terminals do not.

## Memory and performance

Measured for Cortex-M4 (`-Os`, arm-none-eabi-gcc 13.2.1):

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -ffreestanding -Wall -Wextra -Werror \
    -Iinclude -I../common/include -c src/cmdparse.c -o /tmp/cmdparse.o \
    && arm-none-eabi-size /tmp/cmdparse.o
```

| Item | Bytes |
|---|---|
| `cmdparse.o` `.text` (`.data` and `.bss` are 0) | 2327 |
| `eos_cmdparse_t` per instance (RAM) | 36 |
| `eos_cmdparse_cmd_t` per command (flash, strings extra) | 16 |
| line buffer | your choice |

Struct sizes were read with `arm-none-eabi-nm -S` from a file declaring arrays of those sizes.
The object needs `memset`, `strcmp`, `strlen` and `eos_status_str` (from `eos_common`) at link
time. `execute` puts an array of `EOS_CMDPARSE_MAX_ARGS` (16) pointers on the stack, 64 bytes on
Cortex-M4; total stack depth was not measured. The host object (gcc 13.3, x86-64, default Debug
build) has 7285 bytes of text by `size`. Speed was not measured.

## Concurrency and interrupt safety

No locks. Use one instance from one context. `feed` returns `EOS_ERR_BUSY` if a handler calls it
on its own instance, because `argv` points into the line buffer. That flag is not protection
against concurrent callers. The tokenizer and parsers are reentrant.

## Limitations

* ASCII-oriented. Bytes of 0x80 and above pass through, but backspace erases one **byte**, so
  editing a multi-byte UTF-8 character needs several presses and the screen gets out of step.
* No ANSI escape handling: an arrow key inserts `[A` and friends (the ESC byte is ignored).
* No history, completion, or cursor movement. No `\xHH` escapes; use `parse_hex` for bytes.
* Ctrl-C only discards the line being typed; it cannot interrupt a running handler.
* A NUL byte on the wire is ignored, so arguments cannot contain one.
* Error messages are fixed English text.

## Verification

Run on Linux x86-64 with gcc 13.3 and clang 18.1 on 2026-12-23, all passing:
`make test`, `make SAN=1 test`, `make CC=clang test` (14 tests). They include fixed-seed
randomized tests: 5000 encode-then-tokenize round trips, 20000 bytes fed to the line editor and
compared with a model, and 5000 integer round trips. The demo was run with piped input.
`src/cmdparse.c` compiles warning-free for Cortex-M4 with the command above. **Not run on
hardware**, and never connected to a real UART.

## Related

`../common/` (status codes). Textbook: `tb-1-09-function-pointers-callbacks-state-machines`
(command tables and callbacks).

## Licence

MIT - see the repository `LICENSE`.
