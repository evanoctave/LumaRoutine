---
id: dbg-012-release-tool-phantom-file-readme
title: "The release tool that asks for a file nobody built"
type: challenge
domain: debugging
tags: [c, strings, arena-allocator, cli, gdb, watchpoint]
difficulty: 2
status: draft
verified: "broken tree: make test fails (15 of 357 checks); reference solution: make test passes; gcc 13.3 and clang 18.1 on Linux x86-64, -O0 to -O3, also with SAN=1. Not run on macOS."
updated: 2026-12-23
---

# The release tool that asks for a file nobody built

## Scenario

`relman` is a small command-line tool in the release pipeline of a controller product. It reads
a release manifest (which images belong to a release, and where each is loaded) and prints one
line per image with the full path of the file in the build output directory. The next steps of
the release job - checksums and signing - consume that list.

The ticket you were assigned:

> **Release job fails: "no such file out/boot/bl2.binapp"**
>
> Since the bootloader team renamed their artefact from `boot/bl.bin` to `boot/bl2.bin`, the
> signing step aborts because `relman` hands it a path that does not exist. The file
> `out/boot/bl2.bin` is there.
>
> Things we tried:
>
> * Renaming the artefact to `boot/bl_2.bin` makes the job green again. That is the current
>   workaround, and nobody can say why it works.
> * Matteo ran the job with the output directory `dist` instead of `out` to rule out a stale
>   directory. The bootloader path is then correct - and the FPGA bitstream path is wrong
>   instead.
> * `relman` has not been touched for two years. It was built with `-Wall -Wextra -Werror` then
>   and it still is, no warnings.
> * We ran it under Valgrind and under AddressSanitizer: both are silent.

## What you observe

```console
$ make run
build/relman data/release.manifest out
bootloader   0x08000000  out/boot/bl2.binapp
app          0x08008000  out/app/ctrl200.bin
fpga         -           out/fpga/top_rev_c2.bit
params       0x080E0000  out/cfg/factory_defaults.bin
build/relman data/release.manifest dist
bootloader   0x08000000  dist/boot/bl2.bin
app          0x08008000  dist/app/ctrl200.bin
fpga         -           dist/fpga/top_rev_c2.bitparams
params       0x080E0000  dist/cfg/factory_defaults.bin
```

The manifest (`data/release.manifest`) is the same in both runs; only the output directory
differs.

```console
$ make test
...
test_join_then_allocate
  first mismatch: dir length 1, file length 6
       want "d/rrrrrr"
       got  "d/rrrrrrNEXT"
  42 of 336 length combinations are wrong
...
357 checks, 15 failed
RESULT: FAIL
```

## Your task

1. Find out which lines of the manifest are affected for a given output directory, and state
   the rule. You should be able to predict, without running the tool, what
   `build/relman data/release.manifest /` prints - then check your prediction.
2. Find the defect and explain why Valgrind and AddressSanitizer do not report it.
3. Fix it. `make test` must pass. Explain why renaming the file to `bl_2.bin` "fixed" the job.

## Rules

* You may edit anything in `src/`.
* Do not edit `tests/`, `include/`, `data/` or the `Makefile`. The headers document the contract
  the tests check.
* The arena allocator is part of the design; replacing it with `malloc` is not the fix.
* Do not look into `solution/` or `hints.md` before you have a hypothesis you can state in one
  sentence. Take the hints one at a time.

## How to run

```bash
make            # builds build/relman and build/test_relman  (-O0 -g, warnings are errors)
make run        # lists the sample manifest for the output directories "out" and "dist"
make test       # exit status 0 only when every check passes
make SAN=1 test # the same, with AddressSanitizer and UndefinedBehaviorSanitizer
make clean
build/relman data/release.manifest <any-directory-name>
```

Requires a C11 compiler (`cc`, gcc or clang) and `make`. `gdb` (or `lldb` on macOS) is
recommended.

## What you will practise

* Turning "it depends on the file name" into a precise rule by varying one input at a time.
* Using a debugger watchpoint to catch the instruction that changes one particular byte.
* Understanding what memory-error tools can and cannot see when a program manages its own
  memory.
* Counting bytes for C strings.
