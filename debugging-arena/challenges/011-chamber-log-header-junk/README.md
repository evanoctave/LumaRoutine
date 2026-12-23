---
id: dbg-011-chamber-log-header-junk-readme
title: "The log header the analysis script cannot read"
type: challenge
domain: debugging
tags: [c, strings, csv, data-logger, gdb, struct-layout]
difficulty: 1
status: draft
verified: "broken tree: make test fails (7 of 65 checks); reference solution: make test passes; gcc 13.3 and clang 18.1 on Linux x86-64, also with SAN=1. Not run on macOS."
updated: 2026-12-23
---

# The log header the analysis script cannot read

## Scenario

You have inherited the data logger of a thermal test chamber. A small controller samples a door
switch, a temperature probe, a humidity sensor and the heater drive once a second and writes a
CSV file to an SD card. `src/datalog.c` builds the CSV text; it is shared between the controller
firmware and a host build (`chamberlog`) that prints the same CSV for a canned set of samples.

Hand-over note from the previous owner:

> The logger has been in use for about a year without complaints. Two weeks ago a second chamber
> was installed, so I renamed the channels in the configuration to make the files tell the
> chambers apart (`temp` became `chamber_temp`, `rh` became `chamber_rh`, and so on). Nothing
> else changed - same `datalog.c`, same compiler.
>
> Since then the analysis script refuses every new log file with a `UnicodeDecodeError` on the
> very first line. Old files still load. The data rows look fine in a text editor; the header
> shows a couple of odd characters after one of the column names. I suspected the SD card and
> swapped it: no difference. The host build shows the same thing, so it is not the card and not
> the controller's file system.

## What you observe

```console
$ make run
build/chamberlog > build/chamber.csv
cat -v build/chamber.csv
t_ms,door_switch[bool],chamber_tempM-h^C[degC],chamber_rh[%RH],heater_duty[%]
0,0,23.50,41.2,0.0
1000,0,23.56,41.2,20.0
2000,0,24.03,41.0,50.0
3000,1,24.01,43.9,50.0
4000,0,25.45,41.3,100.0
```

`cat -v` prints bytes that are not printable ASCII as `M-x` / `^X`. The same line byte by byte:

```console
$ head -n 1 build/chamber.csv | od -c
0000000   t   _   m   s   ,   d   o   o   r   _   s   w   i   t   c   h
0000020   [   b   o   o   l   ]   ,   c   h   a   m   b   e   r   _   t
0000040   e   m   p 350 003   [   d   e   g   C   ]   ,   c   h   a   m
0000060   b   e   r   _   r   h   [   %   R   H   ]   ,   h   e   a   t
0000100   e   r   _   d   u   t   y   [   %   ]  \n
0000113
```

Reading the file the way the analysis script does:

```console
$ python3 -c "
import csv
with open('build/chamber.csv', encoding='utf-8') as f:
    print(next(csv.reader(f)))
"
...
UnicodeDecodeError: 'utf-8' codec can't decode byte 0xe8 in position 35: invalid continuation byte
```

The unit tests fail as well:

```console
$ make test
...
test_name_lengths
  FAIL tests/test_datalog.c:176  channel_table_is_sane(&g.dl)
  FAIL tests/test_datalog.c:178  is_clean_ascii(line)
  FAIL tests/test_datalog.c:179  text differs
       want "t_ms,abcdefghij[V],abcdefghijk[mA],abcdefghijk[degC],supply_rail[V]\n"
       got  "t_ms,abcdefghij[V],abcdefghijk[mA],abcdefghijkl\xE8\x03[degC],supply_rail_\xE4\x0C[V]\n"
...
65 checks, 7 failed
RESULT: FAIL
```

## Your task

1. Explain where the two stray bytes come from - which object in memory holds them, and why
   they end up in the header. "They are garbage" is not an answer: they have a meaning.
2. Explain why the old configuration never showed the problem.
3. Fix the logger so that it honours the contract documented in `include/datalog.h`.
   `make test` must pass.

## Rules

* You may edit `src/datalog.c` and `src/main.c`.
* Do not edit `tests/`, the `Makefile` or `include/datalog.h` (the controller build shares that
  header; the size of a channel record is not yours to change).
* Do not look into `solution/` or `hints.md` before you have a hypothesis you can state in one
  sentence. Take the hints one at a time.

## How to run

```bash
make            # builds build/chamberlog and build/test_datalog  (-O0 -g, warnings are errors)
make run        # prints the CSV with non-printable bytes made visible
make test       # exit status 0 only when every check passes
make SAN=1 test # the same, with AddressSanitizer and UndefinedBehaviorSanitizer
make clean
```

Requires a C11 compiler (`cc`, gcc or clang) and `make`. `gdb` (or `lldb` on macOS) is useful.

## What you will practise

* Looking at output as bytes (`od -c`, `cat -v`) instead of trusting what a terminal shows.
* Inspecting a struct in a debugger: `print`, `ptype`, `x/<n>xb`.
* Reading the exact contract of a C library function instead of assuming it.
* Reasoning about how members of a struct are laid out next to each other.
